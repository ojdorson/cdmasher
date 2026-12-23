#ifndef SAVED_DISC_H
#define SAVED_DISC_H


#include <String.h>

#include <vector>

#include "Album.h"


// What the person decided about a disc when they ripped it: the details as they were (a match
// they picked, or their own edits), the matches on offer at the time, and the cover chosen.
// It is applied every time the disc goes in again.
struct SavedDisc {
	bool					valid = false;
	bool					edited = false;		// the person's own edits: shown as their own source
	int32					source = 0;			// the LookupSource the album came from
	Album					album;
	// "<source>:<release ID>" for each match offered, and "src:<source>" for each source that
	// was asked, so a later match that wasn't on offer can be told from one that was
	std::vector<BString>	offered;
	BString					cover;
};

bool LoadSavedDisc(const BString& discID, SavedDisc& saved);
// Written whole before it replaces the old record, and flushed, so a crash keeps the old one.
void StoreSavedDisc(const BString& discID, const SavedDisc& saved);
void ForgetSavedDisc(const BString& discID);


#endif
