#ifndef READER_H
#define READER_H


#include <OS.h>
#include <String.h>

#include <atomic>
#include <functional>


// Reads a track's samples straight from the drive. This is quicker than going
// through cdda-fs, and shows the trouble cdda-fs keeps to itself. It does not
// check that what the drive returns is correct.


struct ReadProblems {
	int32		retries = 0;		// requests that had to be repeated
	int32		pauses = 0;			// requests that took unusually long
	bigtime_t	longestPause = 0;

	bool Any() const
	{
		return retries > 0 || pauses > 0;
	}
};


const int32 kCDFrameSize = 2352;

// one request for count frames; false leaves errno set
bool ReadFrames(int device, int32 frame, int32 count, uint8* buffer);
// the 44 bytes ahead of CD audio in a WAV file
void WaveHeader(uint8* header, uint32 dataSize);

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
