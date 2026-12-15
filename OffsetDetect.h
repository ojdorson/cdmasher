#ifndef OFFSET_DETECT_H
#define OFFSET_DETECT_H


#include <String.h>
#include <SupportDefs.h>

#include <vector>

#include "AccurateRip.h"


struct OffsetDetection {
	bool	found = false;
	int32	offset = 0;		// the drive's read offset in samples
	int32	agreeing = 0;	// tracks that gave this answer
	int32	tried = 0;		// tracks looked at
	BString	note;			// why nothing was found, or what was
};

// Finds a drive's read offset from a disc AccurateRip knows, with no list entry needed. Sector 450
// of each track is read, and a window of its audio is slid until its checksum is one that
// AccurateRip holds for that track from one set of rips. Several tracks giving the same shift
// from the same set is hard to get by chance. offsets are as in Disc: the lead-out first, then
// each track's start frame.
OffsetDetection DetectDriveOffset(const BString& device, const std::vector<uint32>& offsets,
	int32 firstTrack, const ARDisc& answer);


#endif
