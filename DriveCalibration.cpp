#include "DriveCalibration.h"

#include <Catalog.h>
#include <Drivers.h>
#include <InterfaceDefs.h>
#include <OS.h>
#include <scsi.h>

#include <algorithm>
#include <inttypes.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DriveCalibration"


static const int32 kSectorSize = 2352;
static const int32 kChunk = 26;				// sectors a read asks for, as the ripper's
static const int32 kRegion = 1560;			// sectors read at each speed: 21 s of audio
static const double kStallMs = 500;


namespace {

class Device {
public:
	Device(const char* path)
		:
		fFd(open(path, O_RDONLY | O_CLOEXEC))
	{
	}

	~Device()
	{
		if (fFd >= 0)
			close(fFd);
	}

	bool IsOpen() const { return fFd >= 0; }

	bool Command(uint8* cdb, int length, void* data, size_t size, bool in = true)
	{
		raw_device_command command;
		memset(&command, 0, sizeof(command));
		memcpy(command.command, cdb, length);
		command.command_length = length;
		command.flags = (in ? B_RAW_DEVICE_DATA_IN : 0) | B_RAW_DEVICE_REPORT_RESIDUAL
			| B_RAW_DEVICE_SHORT_READ_VALID;
		command.data = data;
		command.data_length = size;
		command.sense_data = fSense;
		command.sense_data_length = sizeof(fSense);
		command.timeout = 30000000;
		if (ioctl(fFd, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) != 0)
			return false;
		return command.scsi_status == 0;
	}

	bool Read(int32 lba, int32 count, uint8* buffer)
	{
		uint8 cdb[12] = { 0xBE, 0x04, (uint8)(lba >> 24), (uint8)(lba >> 16), (uint8)(lba >> 8),
			(uint8)lba, (uint8)(count >> 16), (uint8)(count >> 8), (uint8)count, 0x10, 0, 0 };
		return Command(cdb, 12, buffer, (size_t)kSectorSize * count);
	}

	// START STOP UNIT with the disc stopped (and not ejected)
	bool Stop()
	{
		uint8 cdb[6] = { 0x1b, 0, 0, 0, 0x00, 0 };
		return Command(cdb, 6, NULL, 0, false);
	}

	bool SetSpeed(int32 speed)
	{
		// kilobytes a second; 176 is 1x. 0xFFFF asks for the fastest the drive has
		int32 kb = speed <= 0 ? 0xFFFF : std::min(speed * 176, 0xFFFE);
		uint8 cdb[12] = { 0xBB, 0, (uint8)(kb >> 8), (uint8)kb, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0 };
		return Command(cdb, 12, NULL, 0, false);
	}

private:
	int		fFd;
	uint8	fSense[32] = {};
};


uint32
Hash(uint32 hash, const uint8* data, size_t size)
{
	for (size_t i = 0; i < size; i++) {
		hash ^= data[i];
		hash *= 16777619u;
	}
	return hash;
}


double
Milliseconds(bigtime_t from, bigtime_t to)
{
	return (to - from) / 1000.0;
}

}	// namespace


status_t
SetReadSpeed(const char* path, int32 speed)
{
	Device device(path);
	if (!device.IsOpen())
		return B_ERROR;
	return device.SetSpeed(speed) ? B_OK : B_NOT_SUPPORTED;
}


// Reads the region at the current speed: the audio's hash, and how it went.
static void
ReadRegion(Device& device, int32 start, uint8* buffer, SpeedStep& step, uint32& hash)
{
	hash = 2166136261u;
	bigtime_t began = system_time();
	for (int32 done = 0; done < kRegion; done += kChunk) {
		bigtime_t before = system_time();
		if (!device.Read(start + done, kChunk, buffer))
			step.failures++;
		else
			hash = Hash(hash, buffer, (size_t)kSectorSize * kChunk);
		if (Milliseconds(before, system_time()) > kStallMs)
			step.stalls++;
	}
	double seconds = (system_time() - began) / 1e6;
	step.achieved = seconds > 0 ? kRegion / 75.0 / seconds : 0;
}


status_t
CalibrateDrive(const char* path, const std::function<void(const BString&)>& progress,
	const std::atomic<bool>& cancel, CalibrationResult& result)
{
	result = CalibrationResult();
	Device device(path);
	if (!device.IsOpen()) {
		result.error = B_TRANSLATE("The drive couldn't be opened.");
		return B_ERROR;
	}

	uint8 toc[804];
	uint8 tocCommand[10] = { 0x43, 0x00, 0, 0, 0, 0, 1, 0x03, 0x24, 0 };
	if (!device.Command(tocCommand, 10, toc, sizeof(toc))) {
		result.error = B_TRANSLATE("There is no disc in the drive, or it can't be read.");
		return B_ERROR;
	}
	int32 first = -1;
	int32 leadOut = 0;
	bool audio = true;
	for (int i = 4; i + 8 <= ((toc[0] << 8) | toc[1]) + 2; i += 8) {
		int32 lba = (toc[i + 4] << 24) | (toc[i + 5] << 16) | (toc[i + 6] << 8) | toc[i + 7];
		if (toc[i + 2] == 0xaa)
			leadOut = lba;
		else {
			if (first < 0)
				first = lba;
			if (toc[i + 1] & 0x04)
				audio = false;
		}
	}
	if (!audio || first < 0 || leadOut - first < 20000) {
		result.error = B_TRANSLATE("Calibration needs an audio CD of at least five minutes in "
			"the drive.");
		return B_ERROR;
	}

	std::vector<uint8> bufferStore((size_t)kSectorSize * kChunk);
	std::vector<uint8> otherStore((size_t)kSectorSize * kChunk);
	uint8* buffer = bufferStore.data();
	uint8* other = otherStore.data();
	device.SetSpeed(0);

	// a region that reads the same twice: a scratched disc would make every speed look bad
	progress(B_TRANSLATE("Looking for a clean stretch of the disc" B_UTF8_ELLIPSIS));
	int32 regions[2] = { -1, -1 };
	int found = 0;
	const double places[] = { 0.5, 0.3, 0.7, 0.4, 0.6 };
	for (double place : places) {
		if (found == 2 || cancel)
			break;
		int32 start = first + (int32)((leadOut - first - 3000) * place);
		bool same = true;
		for (int32 at = start; at < start + 260 && same; at += kChunk) {
			if (!device.Read(at, kChunk, buffer))
				same = false;
			// somewhere else in between, so each read is a fresh one
			device.Read(at > first + 5000 ? at - 4000 : at + 4000, 1, other);
			if (same && (!device.Read(at, kChunk, other)
					|| memcmp(buffer, other, (size_t)kSectorSize * kChunk) != 0))
				same = false;
		}
		if (same)
			regions[found++] = start;
	}
	if (cancel) {
		result.error = B_TRANSLATE("Stopped.");
		return B_CANCELED;
	}
	if (found == 0) {
		result.error = B_TRANSLATE("The disc doesn't read the same way twice, so no speed can be "
			"judged. It may be scratched or dirty; try another disc.");
		return B_ERROR;
	}

	// how long the drive takes to wake: stop the disc, wait, and time the first read
	progress(B_TRANSLATE("Timing how long the drive takes to wake" B_UTF8_ELLIPSIS));
	device.Stop();
	snooze(4000000);
	{
		bigtime_t began = system_time();
		device.Read(regions[0], kChunk, buffer);
		result.spinUp = Milliseconds(began, system_time());
		result.warmUp = result.spinUp > 500;
	}

	// the reference: slow, and so the most likely to be right
	progress(B_TRANSLATE("Reading the reference" B_UTF8_ELLIPSIS));
	device.SetSpeed(8);
	device.Read(regions[0] - 3000, kChunk, buffer);
	SpeedStep reference;
	uint32 referenceHash;
	ReadRegion(device, regions[0], buffer, reference, referenceHash);

	std::vector<int32> ladder = { 48, 40, 32, 24, 16, 12, 0 };
	for (int32 speed : ladder) {
		if (cancel)
			break;
		BString line;
		if (speed == 0)
			line = B_TRANSLATE("Trying the drive's own default speed" B_UTF8_ELLIPSIS);
		else
			line.SetToFormat(B_TRANSLATE("Trying %" B_PRId32 "×" B_UTF8_ELLIPSIS), speed);
		progress(line);
		device.SetSpeed(speed);
		// one read to pay for the change of speed
		device.Read(regions[0] - 3000, kChunk, buffer);
		SpeedStep step;
		step.speed = speed;
		uint32 hash;
		ReadRegion(device, regions[0], buffer, step, hash);
		step.matches = hash == referenceHash;
		result.steps.push_back(step);
	}
	if (cancel) {
		device.SetSpeed(0);
		result.error = B_TRANSLATE("Stopped.");
		return B_CANCELED;
	}

	// the lowest speed that is clean and nearly as fast as the best clean one: there's no point
	// asking for more than the drive gives
	double best = 0;
	for (const SpeedStep& step : result.steps) {
		if (step.speed != 0 && step.clean())
			best = std::max(best, step.achieved);
	}
	int32 chosen = 0;
	if (best > 0) {
		for (auto it = result.steps.rbegin(); it != result.steps.rend(); ++it) {
			if (it->speed != 0 && it->clean() && it->achieved >= best * 0.97) {
				chosen = it->speed;
				break;
			}
		}
	}

	// the choice must hold on another stretch of the disc; if not, a notch down
	if (chosen != 0 && found == 2 && !cancel) {
		std::vector<int32> candidates;
		for (const SpeedStep& step : result.steps) {
			if (step.speed != 0 && step.speed <= chosen && step.clean())
				candidates.push_back(step.speed);
		}
		std::sort(candidates.rbegin(), candidates.rend());
		progress(B_TRANSLATE("Checking the choice elsewhere on the disc" B_UTF8_ELLIPSIS));
		device.SetSpeed(8);
		device.Read(regions[1] - 3000, kChunk, buffer);
		SpeedStep check;
		uint32 hash2, reference2;
		ReadRegion(device, regions[1], buffer, check, reference2);
		int32 settled = 0;
		for (int32 speed : candidates) {
			device.SetSpeed(speed);
			device.Read(regions[1] - 3000, kChunk, buffer);
			SpeedStep again;
			ReadRegion(device, regions[1], buffer, again, hash2);
			if (again.stalls == 0 && again.failures == 0 && hash2 == reference2) {
				settled = speed;
				break;
			}
		}
		chosen = settled;
	}
	result.speed = chosen;

	// does it answer a repeated read from memory? a disc position, a lot of reading elsewhere,
	// and back
	progress(B_TRANSLATE("Checking for a read cache" B_UTF8_ELLIPSIS));
	device.SetSpeed(0);
	device.Read(regions[0], kChunk, buffer);
	for (int32 k = 0; k < 8000; k += kChunk * 10)
		device.Read(regions[0] + 1000 + k, kChunk, other);
	bigtime_t began = system_time();
	device.Read(regions[0], kChunk, buffer);
	result.cache = Milliseconds(began, system_time()) < 5;
	result.overread = device.Read(leadOut, 1, buffer);
	device.SetSpeed(0);

	// what to tell the person
	BString text;
	if (chosen != 0) {
		const SpeedStep* picked = NULL;
		for (const SpeedStep& step : result.steps) {
			if (step.speed == chosen)
				picked = &step;
		}
		text.SetToFormat(B_TRANSLATE("Reads cleanly at %" B_PRId32 "× (about %.0f× achieved)."),
			chosen, picked != NULL ? picked->achieved : 0.0);
	} else
		text = B_TRANSLATE("No speed read cleanly every time, so the drive keeps its own default.");
	for (const SpeedStep& step : result.steps) {
		if (step.speed != 0)
			continue;
		BString note;
		note.SetToFormat(B_TRANSLATE("The drive's own default: %.1f×, %" B_PRId32 " stalls."),
			step.achieved, step.stalls);
		text << "\n" << note;
	}
	BString settle;
	settle.SetToFormat(result.warmUp
		? B_TRANSLATE("It takes %.1f s to wake from idle, so a warm-up read is turned on.")
		: B_TRANSLATE("It wakes from idle in %.1f s, so a warm-up read isn't needed."),
		result.spinUp / 1000);
	text << "\n" << settle;
	text << "\n" << (result.cache ? B_TRANSLATE("It keeps a read cache.")
		: B_TRANSLATE("No read cache seen."));
	text << " " << (result.overread ? B_TRANSLATE("It can read past the end of the disc.")
		: B_TRANSLATE("It can't read past the end of the disc."));
	result.summary = text;
	result.ok = true;
	return B_OK;
}
