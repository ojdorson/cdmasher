#include "Reader.h"

#include <OS.h>

#include <File.h>
#include <device/scsi.h>

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <utility>
#include <vector>


static const int32 kFramesPerRequest = 32;
static const int32 kRetries = 1;
static const int32 kSingleFrameRetries = 2;
static const int32 kGiveUpAfter = 60;		// frames in a row
// the first request of a track includes finding it, so it isn't counted
static const bigtime_t kPause = 1000000;


// The drive reads into memory the kernel wires for the transfer and unwires afterwards. The
// heap's memory has twice failed that unwiring (a kernel panic in unlock_memory_etc) when
// several drives were ripping, so each reading thread keeps its own area, wired for good, to
// read into, and the frames are copied from it.
namespace {

struct ReadArea {
	area_id	area = -1;
	uint8*	base = NULL;
	size_t	size = 0;

	~ReadArea()
	{
		if (area >= 0)
			delete_area(area);
	}

	uint8* Get(size_t needed)
	{
		if (needed <= size)
			return base;
		if (area >= 0)
			delete_area(area);
		area = -1;
		base = NULL;
		size = 0;
		const size_t rounded = (needed + B_PAGE_SIZE - 1) / B_PAGE_SIZE * B_PAGE_SIZE;
		void* address = NULL;
		area = create_area("cd read buffer", &address, B_ANY_ADDRESS, rounded, B_FULL_LOCK,
			B_READ_AREA | B_WRITE_AREA);
		if (area < 0) {
			area = -1;
			return NULL;
		}
		base = static_cast<uint8*>(address);
		size = rounded;
		return base;
	}
};

}	// namespace


bool
ReadFrames(int device, int32 frame, int32 count, uint8* buffer)
{
	static thread_local ReadArea readArea;
	uint8* target = readArea.Get((size_t)count * kCDFrameSize);
	if (target == NULL)
		target = buffer;
	scsi_read_cd request;
	memset(&request, 0, sizeof(request));
	request.start_m = frame / (75 * 60);
	request.start_s = (frame / 75) % 60;
	request.start_f = frame % 75;
	request.length_m = count / (75 * 60);
	request.length_s = (count / 75) % 60;
	request.length_f = count % 75;
	request.buffer_length = count * kCDFrameSize;
	request.buffer = reinterpret_cast<char*>(target);
	request.play = false;
	if (ioctl(device, B_SCSI_READ_CD, &request, sizeof(request)) != 0)
		return false;
	if (target != buffer)
		memcpy(buffer, target, (size_t)count * kCDFrameSize);
	return true;
}


// Some drives take many seconds to give up on one bad sector, and a scratch can hold hundreds.
// A request that took that long to fail isn't repeated; once a track has spent its budget on
// failures, each further failure makes the next, doubling stretch of frames count as lost
// without being tried, so the end of the damage is found in a few more reads.
static const bigtime_t kSlowFailure = 3000000;
static const bigtime_t kErrorBudget = 45000000;


// Repeats a failing request once, then takes its frames one at a time. A frame the drive won't
// give, even after a second try, is left as silence and noted. The drive is judged gone only if
// a long run of failures is followed by one more at a place that read well.
static status_t
ReadRequest(int device, int32 frame, int32 count, uint8* buffer, int32 probeFrame,
	const std::atomic<bool>& cancel, ReadProblems& problems, int32& failedInARow,
	const std::function<void(int32)>& tick)
{
	auto read = [&](int32 first, int32 n, uint8* into) {
		const bigtime_t start = system_time();
		const bool ok = ReadFrames(device, first, n, into);
		if (!ok) {
			problems.failedReads++;
			problems.errorTime += system_time() - start;
		}
		return std::make_pair(ok, system_time() - start);
	};
	for (int32 attempt = 0; attempt <= kRetries; attempt++) {
		if (cancel)
			return B_CANCELED;
		if (attempt > 0)
			problems.retries++;
		const auto result = read(frame, count, buffer);
		if (result.first) {
			failedInARow = 0;
			return B_OK;
		}
		// one that took seconds to fail will fail again
		if (result.second > kSlowFailure)
			break;
	}
	int32 skipLength = 1;
	for (int32 i = 0; i < count; i++) {
		bool done = false;
		// in a stretch that fails, a second try seldom helps
		const int32 attempts = failedInARow > 0 || problems.errorTime > kErrorBudget
			? 1 : kSingleFrameRetries;
		for (int32 attempt = 0; attempt < attempts && !done; attempt++) {
			if (cancel)
				return B_CANCELED;
			problems.retries++;
			const auto result = read(frame + i, 1, buffer + i * kCDFrameSize);
			done = result.first;
			if (!done && result.second > kSlowFailure)
				break;
		}
		if (done) {
			failedInARow = 0;
			skipLength = 1;
		} else {
			memset(buffer + i * kCDFrameSize, 0, kCDFrameSize);
			problems.unreadable.push_back(frame + i);
			if (++failedInARow >= kGiveUpAfter) {
				std::vector<uint8> probe(kCDFrameSize);
				if (!ReadFrames(device, probeFrame, 1, probe.data())
						&& !ReadFrames(device, probeFrame, 1, probe.data()))
					return B_IO_ERROR;
				failedInARow = 0;
			}
			if (problems.errorTime > kErrorBudget && failedInARow >= 2) {
				for (int32 k = 0; k < skipLength && i + 1 < count; k++) {
					i++;
					memset(buffer + i * kCDFrameSize, 0, kCDFrameSize);
					problems.unreadable.push_back(frame + i);
					problems.skipped++;
					tick(i + 1);
				}
				skipLength = std::min<int32>(skipLength * 2, 32);
			}
		}
		tick(i + 1);
	}
	return B_OK;
}


static void
PutLittle(uint8* at, uint32 value, int bytes)
{
	for (int i = 0; i < bytes; i++)
		at[i] = value >> (8 * i);
}


void
WaveHeader(uint8* header, uint32 dataSize)
{
	memcpy(header, "RIFF....WAVEfmt ", 16);
	PutLittle(header + 4, dataSize + 36, 4);
	PutLittle(header + 16, 16, 4);			// format chunk size
	PutLittle(header + 20, 1, 2);			// PCM
	PutLittle(header + 22, 2, 2);			// channels
	PutLittle(header + 24, 44100, 4);
	PutLittle(header + 28, 44100 * 4, 4);	// bytes per second
	PutLittle(header + 32, 4, 2);			// bytes per sample frame
	PutLittle(header + 34, 16, 2);			// bits per sample
	memcpy(header + 36, "data", 4);
	PutLittle(header + 40, dataSize, 4);
}


void
WarmUpDrive(const BString& device, int32 firstFrame, int32 endFrame, int32 seconds,
	bigtime_t maxTime, const std::atomic<bool>& cancel)
{
	int fd = open(device.String(), O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return;
	std::vector<uint8> buffer(kFramesPerRequest * kCDFrameSize);
	const bigtime_t start = system_time();
	const int32 last = std::min(firstFrame + seconds * 75, endFrame);
	for (int32 frame = firstFrame; frame < last && !cancel
			&& system_time() - start < maxTime; frame += kFramesPerRequest) {
		if (!ReadFrames(fd, frame, std::min(kFramesPerRequest, last - frame), buffer.data()))
			break;
	}
	close(fd);
}


status_t
ReadTrackDirect(const BString& devicePath, int32 startFrame, int32 frameCount, int32 offset,
	int32 firstFrame, int32 endFrame, const BString& targetPath,
	const std::atomic<bool>& cancel,
	const std::function<void(const void*, size_t, float)>& receive, ReadProblems& problems)
{
	if (devicePath.IsEmpty() || startFrame <= 0 || frameCount <= 0 || endFrame <= firstFrame)
		return B_BAD_VALUE;

	BFile target(targetPath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (target.InitCheck() != B_OK)
		return target.InitCheck();
	const int64 trackSize = (int64)frameCount * kCDFrameSize;
	uint8 header[44];
	WaveHeader(header, trackSize);
	if (target.Write(header, sizeof(header)) != (ssize_t)sizeof(header))
		return B_DEVICE_FULL;

	int device = open(devicePath.String(), O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return errno;

	// the corrected track starts "skip" bytes into the frame at "from"
	const int64 shift = (int64)offset * 4;
	int64 wholeFrames = shift / kCDFrameSize;
	int64 skip = shift % kCDFrameSize;
	if (skip < 0) {
		skip += kCDFrameSize;
		wholeFrames--;
	}
	const int32 from = startFrame + wholeFrames;
	const int32 needed = frameCount + (skip > 0 ? 1 : 0);

	std::vector<uint8> buffer(kFramesPerRequest * kCDFrameSize);
	status_t status = B_OK;
	int64 written = 0;
	int32 failedInARow = 0;
	bool first = true;
	for (int32 done = 0; done < needed && status == B_OK;) {
		int32 frame = from + done;
		int32 count = std::min(kFramesPerRequest, needed - done);

		if (frame < firstFrame || frame >= endFrame) {
			count = frame < firstFrame ? std::min(count, firstFrame - frame) : count;
			memset(buffer.data(), 0, count * kCDFrameSize);
		} else {
			count = std::min(count, endFrame - frame);
			bigtime_t start = system_time();
			const std::function<void(int32)> tick = [&](int32 doneInRequest) {
				// the retries can take minutes: say so as each frame is settled
				receive(buffer.data(), 0, (float)(written + (int64)doneInRequest * kCDFrameSize)
					/ trackSize);
			};
			status = ReadRequest(device, frame, count, buffer.data(), startFrame, cancel, problems,
				failedInARow, tick);
			bigtime_t took = system_time() - start;
			if (status != B_OK)
				break;
			if (first) {
				problems.began = start;
				problems.firstRequest = took;
			} else if (took >= kPause) {
				problems.pauses++;
				problems.longestPause = std::max(problems.longestPause, took);
				problems.where.push_back({ done / 75, start - problems.began, took });
			}
			first = false;
		}
		if (cancel) {
			status = B_CANCELED;
			break;
		}

		int64 begin = done == 0 ? skip : 0;
		int64 size = std::min((int64)count * kCDFrameSize - begin, trackSize - written);
		if (size > 0) {
			if (target.Write(buffer.data() + begin, size) != size) {
				status = B_DEVICE_FULL;
				break;
			}
			written += size;
			receive(buffer.data() + begin, size, (float)written / trackSize);
		}
		done += count;
	}
	close(device);
	// a drive that answers nothing at all isn't one a retry or the file system will fix; a
	// scratch fails some sectors, so ask for one that read well a moment ago
	if (status == B_IO_ERROR) {
		int again = open(devicePath.String(), O_RDONLY | O_CLOEXEC);
		if (again >= 0) {
			std::vector<uint8> probe(kCDFrameSize);
			problems.noAnswer = !ReadFrames(again, std::max(firstFrame, startFrame), 1, probe.data())
				&& !ReadFrames(again, std::max(firstFrame, startFrame), 1, probe.data());
			close(again);
		} else
			problems.noAnswer = true;
	}
	if (status == B_OK && written != trackSize)
		status = B_IO_ERROR;
	return status;
}
