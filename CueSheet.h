#ifndef CUE_SHEET_H
#define CUE_SHEET_H


#include "RipLog.h"


// Writes a cue sheet next to the files each format saved, listing them in track
// order. A hidden track before track 1 is noted, since a cue sheet can't number it.
// A sheet from an earlier rip of the same disc is replaced. Returns false if any
// couldn't be written.
bool WriteCueSheets(const RipJob& job, const std::vector<TrackLog>& tracks);


#endif
