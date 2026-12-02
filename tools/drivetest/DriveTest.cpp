// Tests how a CD drive behaves with an audio CD in it and writes the result as JSON.
// Read-only: it only reads from the disc, and asks the drive about itself.
//
// drivetest <output.json> [label]
//
// Run it on Haiku with CD Masher closed and an audio CD mounted. It takes about five
// minutes. Use the same disc in every drive to compare drives.

#include <Application.h>
#include <Drivers.h>
#include <File.h>
#include <Roster.h>
#include <device/scsi.h>

#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <vector>

#include "Disc.h"
#include "DriveInfo.h"
#include "DriveOffsets.h"
#include "Reader.h"


static const bigtime_t kStall = 400000;		// a request this slow is a stall
static const int32 kPass = 4800;			// frames: 64 seconds of audio


static BString
Json(const BString& text)
{
	BString clean(text);
	clean.ReplaceAll("\\", "/");
	clean.ReplaceAll("\"", "'");
	return clean;
}


static uint32
CRC32(const uint8* data, size_t size, uint32 crc = 0xffffffff)
{
	static uint32 table[256];
	static bool made = false;
	if (!made) {
		for (uint32 i = 0; i < 256; i++) {
			uint32 value = i;
			for (int bit = 0; bit < 8; bit++)
				value = value & 1 ? 0xedb88320 ^ (value >> 1) : value >> 1;
			table[i] = value;
		}
		made = true;
	}
	for (size_t i = 0; i < size; i++)
		crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
	return crc;
}


struct Stall {
	double	length;		// seconds
	double	at;			// seconds of audio into the pass
	double	into;		// seconds since the pass began
};


struct PassResult {
	std::vector<Stall>	stalls;
	double				seconds = 0;
	double				speed = 0;	// times playback
	bool				failed = false;
};


static PassResult
Pass(const char* device, int32 from, int32 frames)
{
	PassResult result;
	int fd = open(device, O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		result.failed = true;
		return result;
	}
	std::vector<uint8> buffer(32 * kCDFrameSize);
	bigtime_t begin = system_time();
	for (int32 done = 0; done < frames; done += 32) {
		bigtime_t start = system_time();
		if (!ReadFrames(fd, from + done, 32, buffer.data())) {
			result.failed = true;
			break;
		}
		bigtime_t took = system_time() - start;
		if (took >= kStall)
			result.stalls.push_back({ took / 1e6, done / 75.0, (start - begin) / 1e6 });
	}
	result.seconds = (system_time() - begin) / 1e6;
	result.speed = result.seconds > 0 ? frames / 75.0 / result.seconds : 0;
	close(fd);
	return result;
}


static BString
StallsJson(const PassResult& pass)
{
	BString json("[");
	for (size_t i = 0; i < pass.stalls.size(); i++) {
		BString one;
		one.SetToFormat("%s{\"length\":%.2f,\"at\":%.1f,\"into\":%.1f}", i ? "," : "",
			pass.stalls[i].length, pass.stalls[i].at, pass.stalls[i].into);
		json << one;
	}
	return json << "]";
}


static BString
PassJson(const char* name, const PassResult& pass)
{
	BString json;
	json.SetToFormat("{\"name\":\"%s\",\"seconds\":%.1f,\"speed\":%.1f,\"failed\":%s,"
		"\"stalls\":", name, pass.seconds, pass.speed, pass.failed ? "true" : "false");
	return json << StallsJson(pass) << "}";
}


static double
StallTotal(const PassResult& pass)
{
	double total = 0;
	for (const Stall& stall : pass.stalls)
		total += stall.length;
	return total;
}


static std::vector<uint8>
Sense(const char* path, int page)
{
	std::vector<uint8> out;
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return out;
	uint8 data[256] = {}, sense[64];
	raw_device_command c;
	memset(&c, 0, sizeof(c));
	c.command[0] = 0x5A;
	c.command[1] = 0x08;
	c.command[2] = page;
	c.command[8] = 255;
	c.command_length = 10;
	c.data = data;
	c.data_length = 255;
	c.sense_data = sense;
	c.sense_data_length = sizeof(sense);
	c.flags = B_RAW_DEVICE_DATA_IN;
	c.timeout = 10000000;
	if (ioctl(fd, B_RAW_DEVICE_COMMAND, &c, sizeof(c)) == 0 && c.scsi_status == 0) {
		int length = (data[0] << 8 | data[1]) + 2;
		for (int i = 8; i < length && i < 120; i++)
			out.push_back(data[i]);
	}
	close(fd);
	return out;
}


// the region everything is compared over: 20 seconds, ten seconds into track 1
static const int32 kRegion = 1500;


static uint32
RegionCRC(const char* device, int32 firstFrame, int32 offset, bool& ok)
{
	ok = false;
	int fd = open(device, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return 0;
	// the samples that belong to the region start offset samples later in what the
	// drive returns
	int64 startByte = (int64)firstFrame * kCDFrameSize + (int64)offset * 4;
	int64 first = startByte / kCDFrameSize;
	if (startByte < 0 && startByte % kCDFrameSize != 0)
		first--;
	int64 skip = startByte - first * kCDFrameSize;
	std::vector<uint8> buffer((kRegion + 2) * kCDFrameSize);
	for (int32 done = 0; done < kRegion + 2; done += 32) {
		int32 count = std::min(32, kRegion + 2 - done);
		if (!ReadFrames(fd, first + done, count, buffer.data() + done * kCDFrameSize)) {
			close(fd);
			return 0;
		}
	}
	close(fd);
	ok = true;
	return ~CRC32(buffer.data() + skip, (size_t)kRegion * kCDFrameSize);
}


int
main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc < 2) {
		puts("usage: drivetest <output.json> [label]");
		return 2;
	}
	BApplication app("application/x-vnd.test-drivetest");
	if (be_roster->IsRunning("application/x-vnd.OJDorson-CDMasher")) {
		puts("CD Masher is open - close it first");
		return 1;
	}
	Disc disc;
	if (FindDisc(disc) != B_OK) {
		puts("no audio CD mounted");
		return 1;
	}
	const char* device = disc.device.String();
	DriveInfo drive;
	IdentifyDrive(device, drive);
	const std::vector<Track>& tracks = disc.info.tracks;
	int32 audioStart, audioEnd;
	AudioRange(tracks, audioStart, audioEnd);
	const int32 t1 = tracks[0].startFrame;
	time_t now = time(NULL);
	char when[32];
	strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", localtime(&now));

	BString json("{");
	json << "\"tool\":\"drivetest 1\",\"date\":\"" << when << "\",\"label\":\""
		<< Json(argc > 2 ? argv[2] : "") << "\",\"device\":\"" << Json(device) << "\",";
	json << "\"vendor\":\"" << Json(drive.vendor) << "\",\"model\":\"" << Json(drive.model)
		<< "\",\"firmware\":\"" << Json(drive.firmware) << "\",";
	BString discJson;
	discJson.SetToFormat("\"disc\":{\"id\":\"%s\",\"title\":\"%s\",\"tracks\":%d,"
		"\"audioSeconds\":%.0f},", Json(disc.id).String(), Json(disc.info.title).String(),
		(int)tracks.size(), (audioEnd - audioStart) / 75.0);
	json << discJson;
	printf("%s %s (firmware %s) | disc: %s, %d tracks\n", drive.vendor.String(),
		drive.model.String(), drive.firmware.String(), disc.info.title.String(),
		(int)tracks.size());

	// what the drive says about itself
	std::vector<uint8> caps = Sense(device, 0x2A);
	std::vector<uint8> power = Sense(device, 0x1A);
	BString capsJson("\"capabilities\":{");
	if (caps.size() >= 16) {
		double maxSpeed = ((caps[8] << 8) | caps[9]) / 176.4;
		int bufferKiB = (caps[12] << 8) | caps[13];
		BString c;
		c.SetToFormat("\"maxReadSpeed\":%.1f,\"bufferKiB\":%d,\"cdda\":%s,\"accurateStream\":%s,"
			"\"c2Pointers\":%s,\"isrc\":%s,\"upc\":%s", maxSpeed, bufferKiB,
			caps[5] & 1 ? "true" : "false", caps[5] & 2 ? "true" : "false",
			caps[5] & 16 ? "true" : "false", caps[5] & 32 ? "true" : "false",
			caps[5] & 64 ? "true" : "false");
		capsJson << c;
		printf("  capabilities: up to %.0fx, %d KiB buffer, accurate stream %s, C2 pointers %s\n",
			maxSpeed, bufferKiB, caps[5] & 2 ? "claimed" : "no", caps[5] & 16 ? "claimed" : "no");
	}
	capsJson << "},";
	json << capsJson;
	BString powerJson("\"power\":{");
	double idleSeconds = -1, standbySeconds = -1;
	if (power.size() >= 12) {
		idleSeconds = power[3] & 2 ? ((power[4] << 24) | (power[5] << 16) | (power[6] << 8)
			| power[7]) / 10.0 : 0;
		standbySeconds = power[3] & 1 ? ((power[8] << 24) | (power[9] << 16) | (power[10] << 8)
			| power[11]) / 10.0 : 0;
		BString p;
		p.SetToFormat("\"idleSeconds\":%.1f,\"standbySeconds\":%.1f", idleSeconds,
			standbySeconds);
		powerJson << p;
		printf("  power: idle after %.1f s, standby after %.1f s\n", idleSeconds,
			standbySeconds);
	}
	powerJson << "},";
	json << powerJson;

	// 1. waking up: a long rest, then shorter ones, reading the start of the disc
	puts("wake-up test (about two minutes)");
	double rest = standbySeconds > 0 ? standbySeconds + 15 : 45;
	snooze((bigtime_t)(rest * 1e6));
	PassResult cold = Pass(device, t1, kPass);
	PassResult warm = Pass(device, t1, kPass);
	printf("  after a %.0f s rest: %zu stalls (%.1f s in all); straight again: %zu stalls\n", rest,
		cold.stalls.size(), StallTotal(cold), warm.stalls.size());
	json << "\"wakeup\":{\"rest\":" << (int)rest << ",\"passes\":[" << PassJson("after rest", cold)
		<< "," << PassJson("straight again", warm);
	for (int gap : { 2, 5, 10 }) {
		snooze(gap * 1000000LL);
		PassResult p = Pass(device, t1, kPass);
		char name[32];
		snprintf(name, sizeof(name), "after %d s idle", gap);
		printf("  after %d s idle: %zu stalls (%.1f s in all)\n", gap, p.stalls.size(),
			StallTotal(p));
		json << "," << PassJson(name, p);
	}
	json << "]},";
	bool warmUpHelps = StallTotal(cold) > 1.0 && StallTotal(warm) < 0.5;

	// 2. speed across the disc, once the drive is settled
	puts("speed profile");
	json << "\"speed\":[";
	const struct { const char* name; int32 from; } places[] = {
		{ "start", audioStart + 150 },
		{ "middle", audioStart + (audioEnd - audioStart) / 2 },
		{ "end", audioEnd - 3000 }
	};
	for (int i = 0; i < 3; i++) {
		Pass(device, places[i].from, 600);		// let it settle there
		PassResult p = Pass(device, places[i].from + 600, 2400);
		printf("  %-6s %.1fx, %zu stalls\n", places[i].name, p.speed, p.stalls.size());
		json << (i ? "," : "") << PassJson(places[i].name, p);
	}
	json << "],";

	// 3. does it read the same each time, and as Haiku's CD file system does
	puts("consistency");
	const int32 region = t1 + 750;
	uint32 crcs[3] = {};
	bool all = true;
	double directSeconds = 0;
	for (int i = 0; i < 3; i++) {
		bool ok;
		bigtime_t start = system_time();
		crcs[i] = RegionCRC(device, region, 0, ok);
		if (i == 0)
			directSeconds = (system_time() - start) / 1e6;
		all = all && ok;
	}
	bool consistent = all && crcs[0] == crcs[1] && crcs[1] == crcs[2];
	// the same stretch of track 1 through the CD file system
	uint32 fsCRC = 0;
	double fsSeconds = 0;
	bool fsOk = false;
	{
		BFile file(tracks[0].path.String(), B_READ_ONLY);
		std::vector<uint8> buffer((size_t)kRegion * kCDFrameSize);
		bigtime_t start = system_time();
		off_t at = 44 + (off_t)750 * kCDFrameSize;
		if (file.InitCheck() == B_OK
			&& file.ReadAt(at, buffer.data(), buffer.size()) == (ssize_t)buffer.size()) {
			fsCRC = ~CRC32(buffer.data(), buffer.size());
			fsOk = true;
		}
		fsSeconds = (system_time() - start) / 1e6;
	}
	bool sameAsFS = fsOk && all && crcs[0] == fsCRC;
	printf("  three direct reads %s; direct %s the CD file system (%.1f s direct, %.1f s file system)\n",
		consistent ? "agree" : "DISAGREE", sameAsFS ? "matches" : "DIFFERS FROM", directSeconds,
		fsSeconds);
	BString consistencyJson;
	consistencyJson.SetToFormat("\"consistency\":{\"region\":\"20 s, 10 s into track 1\","
		"\"directReadsAgree\":%s,\"directCRC\":\"%08X\",\"fileSystemCRC\":\"%08X\","
		"\"matchesFileSystem\":%s,\"directSeconds\":%.2f,\"fileSystemSeconds\":%.2f},",
		consistent ? "true" : "false", crcs[0], fsCRC, sameAsFS ? "true" : "false",
		directSeconds, fsSeconds);
	json << consistencyJson;

	// 4. the offset from AccurateRip's list, and what the same stretch reads as with it
	puts("offset (needs the network)");
	std::vector<OffsetEntry> entries;
	status_t looked = LookUpOffsets(drive, entries);
	BString offsetJson("\"offset\":{");
	if (looked == B_OK && entries.size() == 1) {
		bool ok;
		uint32 corrected = RegionCRC(device, region, entries[0].offset, ok);
		BString o;
		o.SetToFormat("\"listed\":true,\"value\":%d,\"submissions\":%d,\"agreement\":\"%s\","
			"\"correctedCRC\":\"%08X\",\"crcOk\":%s", (int)entries[0].offset,
			(int)entries[0].submissions, Json(entries[0].agreement).String(), corrected,
			ok ? "true" : "false");
		offsetJson << o;
		printf("  list: %+d samples (%d submissions); corrected checksum of the region %08X\n",
			(int)entries[0].offset, (int)entries[0].submissions, corrected);
	} else if (looked == B_OK && entries.size() > 1) {
		BString o;
		o.SetToFormat("\"listed\":true,\"ambiguous\":%d", (int)entries.size());
		offsetJson << o;
		printf("  list: %zu different entries for this model\n", entries.size());
	} else {
		BString o;
		o.SetToFormat("\"listed\":false,\"lookup\":\"%s\"",
			looked == B_OK ? "not in the list" : "couldn't fetch the list");
		offsetJson << o;
		printf("  list: %s\n", looked == B_OK ? "this drive isn't in it" : "couldn't be fetched");
	}
	offsetJson << "},";
	json << offsetJson;

	// 5. does it keep what it read: the same block again after reading elsewhere
	puts("cache");
	{
		int fd = open(device, O_RDONLY | O_CLOEXEC);
		std::vector<uint8> buffer(75 * kCDFrameSize);
		auto timed = [&](int32 frame) {
			bigtime_t start = system_time();
			for (int32 i = 0; i < 75; i += 25)
				ReadFrames(fd, frame + i, 25, buffer.data());
			return (system_time() - start) / 1e6;
		};
		double a1 = timed(t1 + 3000), b = timed(t1 + 6000), a2 = timed(t1 + 3000);
		close(fd);
		BString cacheJson;
		cacheJson.SetToFormat("\"cache\":{\"firstReadSeconds\":%.3f,\"elsewhereSeconds\":%.3f,"
			"\"rereadSeconds\":%.3f},", a1, b, a2);
		json << cacheJson;
		printf("  a block: %.0f ms; elsewhere: %.0f ms; the block again: %.0f ms\n", a1 * 1000,
			b * 1000, a2 * 1000);
	}

	// what this suggests, as CD Masher would use it
	BString advice;
	advice.SetToFormat("\"suggestion\":{\"warmUp\":%s,\"directRead\":%s}", warmUpHelps ? "true"
		: "false", sameAsFS && consistent ? "true" : "false");
	json << advice << "}\n";
	printf("suggested: warm-up %s; direct reading %s\n", warmUpHelps ? "on" : "off",
		sameAsFS && consistent ? "on" : "check by hand");

	BFile out(argv[1], B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (out.InitCheck() != B_OK || out.Write(json.String(), json.Length()) != json.Length()) {
		puts("couldn't write the result");
		return 1;
	}
	puts("done");
	return 0;
}
