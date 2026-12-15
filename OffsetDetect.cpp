#include "OffsetDetect.h"

#include <fcntl.h>
#include <unistd.h>

#include <map>
#include <utility>

#include "Reader.h"


static const int32 kSectorSamples = 588;
static const int32 kFramesBefore = 6;		// read from here, so the window can slide earlier
static const int32 kFramesRead = 20;
static const int32 kRange = 3500;			// samples either way


OffsetDetection
DetectDriveOffset(const BString& device, const std::vector<uint32>& offsets, int32 firstTrack,
	const ARDisc& answer)
{
	OffsetDetection result;
	const int32 tracks = AccurateRipTrackCount(offsets, firstTrack);
	if (tracks < 1 || !answer.found) {
		result.note = "AccurateRip doesn't know this disc.";
		return result;
	}
	int fd = open(device.String(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		result.note = "The drive couldn't be opened.";
		return result;
	}
	std::map<std::pair<int32, int32>, int32> votes;		// (shift, set) -> tracks
	std::vector<uint8> buffer((size_t)kFramesRead * kCDFrameSize);
	for (int32 t = 0; t < tracks && t < (int32)answer.tracks.size(); t++) {
		const uint32 start = offsets[firstTrack + t];
		const uint32 end = t + 1 < tracks ? offsets[firstTrack + t + 1] : offsets[0];
		// sector 450 must lie well inside the track
		if (end < start + 450 + kFramesRead || answer.tracks[t].empty())
			continue;
		if (!ReadFrames(fd, start + 450 - kFramesBefore, kFramesRead, buffer.data()))
			continue;
		result.tried++;
		const uint32* samples = reinterpret_cast<const uint32*>(buffer.data());
		const int32 base = kFramesBefore * kSectorSamples;
		for (int32 k = -kRange; k <= kRange; k++) {
			uint32 sum = 0;
			bool silent = true;
			for (int32 i = 0; i < kSectorSamples; i++) {
				const uint32 value = samples[base + k + i];
				sum += value * (uint32)(i + 1);
				silent = silent && value == 0;
			}
			if (silent)
				continue;
			for (const ARSubmission& submission : answer.tracks[t]) {
				if (submission.crc450 == sum)
					votes[{ k, submission.set }]++;
			}
		}
	}
	close(fd);
	if (result.tried == 0) {
		result.note = "No track was long enough to read, or the disc couldn't be read.";
		return result;
	}
	int32 best = 0;
	for (const auto& entry : votes) {
		if (entry.second > best) {
			best = entry.second;
			result.offset = entry.first.first;
		}
	}
	// one track has to be enough when that is all there is, but not by itself when there are more
	const int32 needed = result.tried >= 3 ? 2 : 1;
	if (best < needed) {
		result.note = "The audio doesn't line up with any record at any offset within about "
			"+-3500 samples. This disc may be a pressing AccurateRip doesn't hold.";
		return result;
	}
	result.found = true;
	result.agreeing = best;
	return result;
}
