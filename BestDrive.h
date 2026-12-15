#ifndef BEST_DRIVE_H
#define BEST_DRIVE_H


#include <String.h>


// Reads the stretches that stayed in doubt on a disc's unverified tracks once, on this drive,
// and keeps how long it took and how much it refused. Run on the same disc in each drive, the
// results rank the drives for that disc. Returns what to tell the user; empty text if the disc
// has no tracks in doubt.
BString TestTroubleSpots(const BString& device, const BString& drive, const BString& discID,
	bool& tested);


#endif
