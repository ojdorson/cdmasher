#ifndef CLEANUP_H
#define CLEANUP_H


#include <String.h>

#include <time.h>
#include <vector>


// What CD Masher keeps on disk beyond the music, and for how long. Everything here can be
// fetched or made again except the readings kept for Recover (the records) and the logs of
// problems, which have their own year of retention.
//
// work files, hidden work folders   removed at launch: nothing can be using them then
// cached answers from the web       two days (they are read for one)
// cover pictures                    30 days, and at most 200 MB (they are fetched again)
// kept audio of failed encodes      30 days
// old reading pools (merge)         when no record of the disc is left, or after a year
// the drive log                     one year

// Removes the files in a folder (and the emptied folders in it) that haven't changed for the
// time given. Returns the bytes freed.
int64 RemoveOlderThan(const BString& folder, time_t seconds, time_t now = time(NULL));

// Removes the oldest files of a folder until it holds no more than the bytes given.
int64 LimitFolderBytes(const BString& folder, int64 most);

// Removes everything in a folder that hasn't changed for the time given, and the folder itself
// when it is left empty.
int64 RemoveStale(const BString& folder, time_t quiet, time_t now = time(NULL));

// The drive log without the lines older than the time given.
BString TrimDriveLog(const BString& log, time_t oldest);

// All of the above, over the real folders; the output folders are where the hidden work folders
// may be, at the top of their drives and inside them.
void CleanUpStorage(const std::vector<BString>& outputFolders);


#endif
