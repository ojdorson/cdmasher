#ifndef DRIVE_OFFSETS_H
#define DRIVE_OFFSETS_H


#include <String.h>

#include <vector>

#include "DriveInfo.h"


struct OffsetEntry {
	BString	name;
	int32	offset = 0;
	int32	submissions = 0;
	BString	agreement;
};


// Fetches AccurateRip's public list of drive offsets and returns the entries
// for this drive. Called only when the user asks; the list isn't kept.
status_t LookUpOffsets(const DriveInfo& drive, std::vector<OffsetEntry>& matches);
void MatchOffsets(const BString& page, const DriveInfo& drive,
	std::vector<OffsetEntry>& matches);

// Reads part of the audio CD in the drive to see that it reads the same twice
// and that the offset moves the samples as it should. It can't tell whether the
// offset itself is right. B_ENTRY_NOT_FOUND means the drive has no audio CD.
status_t CheckOffset(const DriveInfo& drive, int32 offset, bool& consistent, bool& applied);


#endif
