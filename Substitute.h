#ifndef SUBSTITUTE_H
#define SUBSTITUTE_H


#include <String.h>
#include <SupportDefs.h>

#include <vector>


// A file in the library that holds the same MusicBrainz recording as a track that never
// verified, from another release and itself checked against a database.
struct SubstituteSource {
	BString	path;
	BString	album;			// the release it came from
	BString	releaseID;
	BString	vouchedBy;		// "AccurateRip", "CTDB" or "drives agreeing"
	int32	confidence = 0;
	bool	lossless = false;
};

// The sources for a recording, lossless and best-vouched first. Files of the release or disc
// given are left out, and so are copies that were themselves substituted.
std::vector<SubstituteSource> FindSubstituteSources(const BString& recordingID,
	const BString& title, const BString& excludeReleaseID, const BString& excludeDiscID);


#endif
