#ifndef DRIVE_REPORT_H
#define DRIVE_REPORT_H


#include <String.h>
#include <Window.h>

#include <vector>

#include "DriveInfo.h"


// What the settings say about one drive; the make, model and firmware are asked of the drive.
struct DriveReportEntry {
	BString	device;
	BString	offset;
	BString	source;
	BString	speed;
	BString	calibration;
	bool	warmUp;
};

// One report for every drive in the list, under a single heading. Asks each drive who it is,
// so it is for a thread of its own.
BString BuildDrivesReport(const std::vector<DriveReportEntry>& entries);


// Shows a drive report to be read, copied or sent as a GitHub issue. Nothing is sent until the
// person chooses to.
class DriveReportWindow : public BWindow {
public:
								DriveReportWindow(const BString& driveName, const BString& report);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_CopyReport();

			BString				fDriveName;
			BString				fReport;
};


#endif
