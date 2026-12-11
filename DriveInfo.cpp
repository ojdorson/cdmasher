#include "DriveInfo.h"

#include <atomic>

#include <Directory.h>
#include <Drivers.h>
#include <Entry.h>
#include <Path.h>
#include <device/scsi.h>

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>


static const uint8 kOpticalType = 5;


static BString
Field(const uint8* data, int length)
{
	BString text(reinterpret_cast<const char*>(data), length);
	return text.Trim();
}


static std::atomic<bool> sDriveClaimed(false);


bool
ClaimDrive()
{
	return !sDriveClaimed.exchange(true);
}


void
ReleaseDrive()
{
	sDriveClaimed = false;
}


status_t
StartDriveMotor(const char* path)
{
	int device = open(path, O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return errno;

	uint8 sense[64];
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command[0] = 0x1b;		// START STOP UNIT
	command.command[1] = 1;			// answer without waiting for the motor
	command.command[4] = 1;			// start; the eject bit stays clear
	command.command_length = 6;
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 10000000;
	status_t status = ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0
		&& command.scsi_status == 0 ? B_OK : B_IO_ERROR;
	close(device);
	return status;
}


status_t
IdentifyDrive(const char* path, DriveInfo& info)
{
	int device = open(path, O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return errno;

	uint8 data[96] = {};
	uint8 sense[32] = {};
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command[0] = 0x12;		// INQUIRY
	command.command[4] = sizeof(data);
	command.command_length = 6;
	command.flags = B_RAW_DEVICE_DATA_IN | B_RAW_DEVICE_REPORT_RESIDUAL
		| B_RAW_DEVICE_SHORT_READ_VALID;
	command.data = data;
	command.data_length = sizeof(data);
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 6000000;

	status_t status = ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0
		? B_OK : (status_t)errno;
	close(device);
	if (status != B_OK)
		return status;
	if ((data[0] & 0x1f) != kOpticalType)
		return B_BAD_TYPE;

	info.device = path;
	info.vendor = Field(data + 8, 8);
	info.model = Field(data + 16, 16);
	info.firmware = Field(data + 32, 4);
	return B_OK;
}


static void
Search(const char* folder, std::vector<DriveInfo>& drives)
{
	BDirectory directory(folder);
	BEntry entry;
	while (directory.GetNextEntry(&entry) == B_OK) {
		BPath path(&entry);
		struct stat st;
		if (entry.GetStat(&st) != B_OK)
			continue;
		if (S_ISDIR(st.st_mode))
			Search(path.Path(), drives);
		else if (strcmp(path.Leaf(), "raw") == 0) {
			DriveInfo info;
			if (IdentifyDrive(path.Path(), info) == B_OK)
				drives.push_back(info);
		}
	}
}


std::vector<DriveInfo>
FindOpticalDrives()
{
	std::vector<DriveInfo> drives;
	Search("/dev/disk", drives);
	return drives;
}
