#ifndef READER_H
#define READER_H


#include <OS.h>
#include <String.h>

#include <atomic>
#include <functional>
#include <vector>


// Reads a track's samples straight from the drive. This is quicker than going
// through cdda-fs, and shows the trouble cdda-fs keeps to itself. It does not
// check that what the drive returns is correct.


struct ReadPause {
	int32		second;		// of the track, where the slow request starts
	bigtime_t	after;		// how long the track had been reading
	bigtime_t	length;
};


struct ReadProblems {
	int32		retries = 0;		// requests that had to be repeated
	int32		pauses = 0;			// requests that took unusually long
	bigtime_t	longestPause = 0;
	std::vector<ReadPause> where;	// each pause, in order
	bigtime_t	began = 0;			// when the first request was made
	bigtime_t	firstRequest = 0;	// how long it took; it isn't counted as a pause
	bool		noAnswer = false;	// not one frame of the track could be read: the drive is gone
	std::vector<int32>	unreadable;	// frames (as in the table of contents) that gave no audio
	int32		skipped = 0;		// of those, frames not even tried, to save time
	int32		failedReads = 0;	// reads the drive turned down
	bigtime_t	errorTime = 0;		// how long those took in all

	bool Any() const
	{
		return retries > 0 || pauses > 0 || !unreadable.empty();
	}
};


const int32 kCDFrameSize = 2352;

// one request for count frames; false leaves errno set
bool ReadFrames(int device, int32 frame, int32 count, uint8* buffer);
// the 44 bytes ahead of CD audio in a WAV file
void WaveHeader(uint8* header, uint32 dataSize);

// Reads, and throws away, up to seconds of audio from firstFrame. A drive that has
// been idle stalls for a moment at a few places as it wakes up; this lets it do that
// here, so the reading that follows isn't held up and isn't taken for trouble. Ends
// early at a read error, when cancelled, or after maxTime microseconds.
void WarmUpDrive(const BString& device, int32 firstFrame, int32 endFrame, int32 seconds,
	bigtime_t maxTime, const std::atomic<bool>& cancel);

// Writes a WAV file holding frameCount frames from startFrame, an absolute
// position as in the disc's table of contents. A frame that can't be read fails
// the whole track. receive() sees the samples in order, with the share of the
// track read so far.
//
// offset is the drive's read offset correction in samples: the track is taken
// that much later in what the drive returns (earlier if negative). Samples that
// would come from before firstFrame or from endFrame on aren't requested; they
// are written as silence.
status_t ReadTrackDirect(const BString& device, int32 startFrame, int32 frameCount,
	int32 offset, int32 firstFrame, int32 endFrame, const BString& target, const std::atomic<bool>& cancel,
	const std::function<void(const void*, size_t, float)>& receive, ReadProblems& problems);


#endif
