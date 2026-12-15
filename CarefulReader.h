#ifndef CAREFUL_READER_H
#define CAREFUL_READER_H


#include <String.h>

#include <functional>
#include <set>

#include "ParanoiaDrive.h"


// Reading through libcdio-paranoia, which rereads and compares overlapping pieces. As
// it only knows how pieces fit each other, the start and end are then compared
// with separate reads to confirm where the whole lies. It can also lose its
// place in silence, so the track is then read once more, plainly, and compared
// throughout. Nothing here can catch a drive that returns the same wrong audio
// every time.


struct CarefulResult {
	int32			shift = 0;				// samples the audio was moved back by
	int32			readErrors = 0;
	std::set<long>	skipped;				// sectors paranoia gave up on
	bool			positionConfirmed = true;
	std::set<long>	disputed;				// sectors the separate reads didn't bear out

	bool Certain() const
	{
		return skipped.empty() && positionConfirmed && disputed.empty();
	}
};


enum CarefulStage {
	CAREFUL_READING,
	CAREFUL_DIFFICULT,		// reading, but nothing new for a while or errors
	CAREFUL_POSITION,
	CAREFUL_COMPARING,
	CAREFUL_REREADING		// settling a difference found by comparing
};


// the part of that share which paranoia's pass takes; comparing takes the rest
const float kParanoiaShare = 0.7f;

// the share of the whole job done, and what is being done now
typedef std::function<void(float, CarefulStage)> CarefulProgress;


const long kSectorValues = 1176;		// 16 bit values in a sector

// Reads count sectors from first, telling progress() how far it has come. B_OK
// means the audio was delivered; result says how far it can be trusted.
status_t CarefulReadSectors(AudioSource& source, const AudioLayout& layout, long first,
	long count, std::vector<int16>& audio, const std::atomic<bool>& cancel,
	const CarefulProgress& progress, CarefulResult& result);

// The careful counterpart of ReadTrackDirect(), with the same positions and
// offset. receive() gets the whole track's samples once they are settled.
// Sectors in result count from the start of the track.
status_t ReadTrackCareful(const BString& device, int32 startFrame, int32 frameCount,
	int32 offset, int32 firstFrame, int32 endFrame, const BString& target,
	const std::atomic<bool>& cancel, const CarefulProgress& progress,
	const std::function<void(const void*, size_t)>& receive, CarefulResult& result,
	int32 normalSpeed = 0);


#endif
