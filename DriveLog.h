#ifndef DRIVE_LOG_H
#define DRIVE_LOG_H


#include <String.h>

#include <utility>
#include <vector>


// One line appended to the drive log: when, what kind of event (rip or calibration), and the
// facts as name=value, tab-separated, so the history of every drive can be compared later.
// The file is ~/config/settings/CDMasher/drive-log.txt.
void LogDriveEvent(const char* kind,
	const std::vector<std::pair<BString, BString>>& fields);


#endif
