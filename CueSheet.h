#ifndef CUE_SHEET_H
#define CUE_SHEET_H


#include "RipLog.h"


// Writes a cue sheet next to the files each format saved, listing them in track
// order. A hidden track before track 1 is noted, since a cue sheet can't number it.
// A sheet from an earlier rip of the same disc is replaced. Returns false if any
// couldn't be written.
bool WriteCueSheets(const RipJob& job, const std::vector<TrackLog>& tracks);


// The cue sheet of a whole-disc image: one file, with each track's INDEX 01 where the disc has
// it, and INDEX 00 at the start when a hidden track comes before track 1. The image starts
// where the album's first track (the hidden one, if there is one) does.
bool WriteImageCueSheet(const Album& album, const BString& cuePath, const BString& imageName);


#endif
