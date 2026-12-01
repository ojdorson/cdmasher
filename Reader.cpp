#include "Reader.h"

#include <File.h>
#include <device/scsi.h>

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <vector>


static const int32 kFramesPerRequest = 32;
static const int32 kRetries = 3;
static const int32 kSingleFrameRetries = 8;
// the first request of a track includes finding it, so it isn't counted
static const bigtime_t kPause = 1000000;


bool
ReadFrames(int device, int32 frame, int32 count, uint8* buffer)
{
	scsi_read_cd request;
	memset(&request, 0, sizeof(request));
	request.start_m = frame / (75 * 60);
	request.start_s = (frame / 75) % 60;
	request.start_f = frame % 75;
	request.length_m = count / (75 * 60);
	request.length_s = (count / 75) % 60;
	request.length_f = count % 75;
	request.buffer_length = count * kCDFrameSize;
	request.buffer = reinterpret_cast<char*>(buffer);
	request.play = false;
	return ioctl(device, B_SCSI_READ_CD, &request, sizeof(request)) == 0;
}


// Repeats a failing request, then takes its frames one at a time.
static status_t
ReadRequest(int device, int32 frame, int32 count, uint8* buffer,
	const std::atomic<bool>& cancel, ReadProblems& problems)
{
	for (int32 attempt = 0; attempt <= kRetries; attempt++) {
		if (cancel)
			return B_CANCELED;
		if (attempt > 0)
			problems.retries++;
		if (ReadFrames(device, frame, count, buffer))
			return B_OK;
	}
	for (int32 i = 0; i < count; i++) {
		bool read = false;
		for (int32 attempt = 0; attempt < kSingleFrameRetries && !read; attempt++) {
			if (cancel)
				return B_CANCELED;
			problems.retries++;
			read = ReadFrames(device, frame + i, 1, buffer + i * kCDFrameSize);
		}
		if (!read)
			return B_IO_ERROR;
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
			status = ReadRequest(device, frame, count, buffer.data(), cancel, problems);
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
	if (status == B_OK && written != trackSize)
		status = B_IO_ERROR;
	return status;
}
