#ifndef DRIVE_INFO_H
#define DRIVE_INFO_H


#include <OS.h>
#include <String.h>

#include <vector>


struct DriveInfo {
	BString	device;		// raw device path
	BString	vendor;
	BString	model;
	BString	firmware;

	// identifies the drive in saved settings, wherever it's plugged in
	BString Name() const
	{
		BString name(vendor);
		name << " " << model;
		return name;
	}
};


// Ripping and the offset check each claim a drive (by its raw device), so they never read it
// at once. ClaimDrive() returns false if it's already claimed.
bool ClaimDrive(const BString& device);
void ReleaseDrive(const BString& device);

// Whether a disc is in the drive and ready.
bool DriveHasMedia(const char* path);

// What a drive is holding, from TEST UNIT READY.
enum TrayCondition {
	TRAY_UNKNOWN = 0,
	TRAY_HAS_DISC,		// a disc is in and ready, or spinning up
	TRAY_EMPTY,			// closed with nothing in it
	TRAY_OPENED			// out
};
TrayCondition DriveTray(const char* path);

// Whether a rip or offset check is reading the drive just now.
bool DriveClaimed(const BString& device);

// Pulls the tray in, for drives that can: B_NOT_SUPPORTED means the drive refuses (a laptop
// drive, whose tray is pushed shut by hand).
status_t LoadTray(const char* path);

// Whether the disc in the drive has a first track that is audio (READ TOC); false for a data
// or blank disc, or none.
bool DiscIsAudio(const char* path);

// Opens the tray, waits for it, and pulls it back in with the disc, waiting until the drive
// is ready again. Only for a drive that is known to close its own tray. Haiku then sees the
// disc arrive as it would for a hand on the tray.
status_t CycleTray(const char* path, bigtime_t restWithTrayOut = 1500000);
// Pushes the tray out, disc or no disc.
status_t OpenTray(const char* path);

// Asks the drive to start the disc spinning, and returns without waiting. Doing
// this before reading keeps at least one drive (HL-DT-ST GUD0N) from stalling a
// few seconds into a cold read. An idle drive stops the disc again by itself.
status_t StartDriveMotor(const char* device);

status_t IdentifyDrive(const char* device, DriveInfo& info);
// Every CD or DVD drive, with or without a disc in it.
std::vector<DriveInfo> FindOpticalDrives();


#endif
