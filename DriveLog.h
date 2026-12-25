#ifndef DRIVE_LOG_H
#define DRIVE_LOG_H


#include <String.h>

#include <time.h>
#include <utility>
#include <vector>


// One line appended to the drive log: when, what kind of event (rip or calibration), and the
// facts as name=value, tab-separated, so the history of every drive can be compared later.
// The file is ~/config/settings/CDMasher/drive-log.txt.
void LogDriveEvent(const char* kind,
	const std::vector<std::pair<BString, BString>>& fields);

// What this drive model has done with the disc since the given time, from the rip lines. The
// second reads them from a log's text, so they can be tried without the real log.
void ParseDriveHistory(const BString& log, const BString& discID, const BString& driveModel,
	time_t since, bool& careful, bool& recovered);
void DriveHistory(const BString& discID, const BString& driveModel, time_t since,
	bool& careful, bool& recovered);


// What this drive model's rips in the log add up to, for the drive report.
struct DriveTotals {
	int32	rips;
	int32	finished;
	int32	tracks;
	int32	careful;
	int32	recovered;
	int32	accurateRipVerified;
	int32	accurateRipChecked;
	int32	ctdbVerified;
	int32	ctdbChecked;
	float	readSum;
	int32	readCount;

			DriveTotals()
				:
				rips(0), finished(0), tracks(0), careful(0), recovered(0),
				accurateRipVerified(0), accurateRipChecked(0), ctdbVerified(0), ctdbChecked(0),
				readSum(0), readCount(0)
			{
			}
};

void ParseDriveTotals(const BString& log, const BString& driveModel, DriveTotals& totals);
void DriveTotalsFor(const BString& driveModel, DriveTotals& totals);


#endif
