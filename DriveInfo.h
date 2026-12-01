#ifndef DRIVE_INFO_H
#define DRIVE_INFO_H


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


// Ripping and the offset check each claim the drive, so they never read it at
// once. ClaimDrive() returns false if it's already claimed.
bool ClaimDrive();
void ReleaseDrive();

status_t IdentifyDrive(const char* device, DriveInfo& info);
// Every CD or DVD drive, with or without a disc in it.
std::vector<DriveInfo> FindOpticalDrives();


#endif
