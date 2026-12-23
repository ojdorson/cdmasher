#include "DriveInfo.h"

#include <OS.h>

#include <atomic>
#include <map>
#include <mutex>
#include <set>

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


static std::set<BString> sClaimedDrives;
static std::mutex sClaimLock;


bool
ClaimDrive(const BString& device)
{
	std::lock_guard<std::mutex> lock(sClaimLock);
	return sClaimedDrives.insert(device).second;
}


bool
DriveClaimed(const BString& device)
{
	std::lock_guard<std::mutex> lock(sClaimLock);
	return sClaimedDrives.count(device) > 0;
}


void
ReleaseDrive(const BString& device)
{
	std::lock_guard<std::mutex> lock(sClaimLock);
	sClaimedDrives.erase(device);
}


// START STOP UNIT with the load bit: pulls a tray in. Drives with no motor for it, such as
// a laptop's, ignore it or refuse.
static status_t
StartStopUnit(const char* path, uint8 flags)
{
	int device = open(path, O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return errno;
	uint8 sense[32] = {};
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command[0] = 0x1b;
	command.command[4] = flags;
	command.command_length = 6;
	command.flags = B_RAW_DEVICE_REPORT_RESIDUAL;
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 20000000;
	status_t status = B_OK;
	if (ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) != 0)
		status = B_IO_ERROR;
	else if (command.scsi_status != 0) {
		// illegal request: this drive has no motor to pull its tray in
		status = (sense[2] & 0x0f) == 5 ? B_NOT_SUPPORTED : B_IO_ERROR;
	}
	close(device);
	return status;
}


status_t
LoadTray(const char* path)
{
	return StartStopUnit(path, 0x03);		// load, and start
}


status_t
OpenTray(const char* path)
{
	return StartStopUnit(path, 0x02);		// eject
}


TrayCondition
DriveTray(const char* path)
{
	int device = open(path, O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return TRAY_UNKNOWN;
	uint8 sense[32] = {};
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command_length = 6;		// all zero: TEST UNIT READY
	command.flags = B_RAW_DEVICE_REPORT_RESIDUAL;
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 4000000;
	TrayCondition condition = TRAY_UNKNOWN;
	if (ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0) {
		if (command.scsi_status == 0)
			condition = TRAY_HAS_DISC;
		else if ((sense[2] & 0x0f) == 2) {
			// not ready: 3A is no medium (01 closed, 02 open), 04 is a disc getting ready
			if (sense[12] == 0x3a)
				condition = sense[13] == 0x02 ? TRAY_OPENED : TRAY_EMPTY;
			else if (sense[12] == 0x04)
				condition = TRAY_HAS_DISC;
		}
	}
	close(device);
	return condition;
}


bool
DiscIsAudio(const char* path)
{
	int device = open(path, O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return false;
	uint8 data[16] = {};
	uint8 sense[32] = {};
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command[0] = 0x43;			// READ TOC, the table of contents format
	command.command[6] = 1;				// from track 1
	command.command[8] = sizeof(data);
	command.command_length = 10;
	command.data = data;
	command.data_length = sizeof(data);
	command.flags = B_RAW_DEVICE_DATA_IN | B_RAW_DEVICE_REPORT_RESIDUAL;
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 15000000;
	bool audio = ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0
		&& command.scsi_status == 0 && data[1] >= 10 && data[2] >= 1
		&& (data[5] & 0x04) == 0;		// the data bit of the first track's control field
	close(device);
	return audio;
}


status_t
CycleTray(const char* path, bigtime_t restWithTrayOut)
{
	status_t status = OpenTray(path);
	if (status != B_OK)
		return status;
	for (int tries = 0; tries < 20 && DriveTray(path) != TRAY_OPENED; tries++)
		snooze(500000);
	snooze(restWithTrayOut);
	status = LoadTray(path);
	if (status != B_OK)
		return status;
	for (int tries = 0; tries < 30; tries++) {
		snooze(1500000);
		if (DriveHasMedia(path))
			return B_OK;
	}
	return B_TIMED_OUT;
}


// Whether a disc is in the drive and ready: TEST UNIT READY.
bool
DriveHasMedia(const char* path)
{
	int device = open(path, O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return false;
	uint8 sense[32] = {};
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command_length = 6;		// all zero: TEST UNIT READY
	command.flags = B_RAW_DEVICE_REPORT_RESIDUAL;
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 10000000;
	bool ready = ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0
		&& command.scsi_status == 0;
	close(device);
	return ready;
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


// Asking a drive who it is, again and again, can collide with a tray that is moving, so each
// device is asked once and remembered: its DriveInfo if it is an optical drive, nothing if not.
// An answer that isn't an answer (the drive was busy or resetting) is asked again after a while,
// or the drive would stay out of the list until the program is restarted.
struct KnownDevice {
	bool		optical;
	DriveInfo	info;
	bool		certain;
	bigtime_t	asked;
};
static const bigtime_t kAskAgainAfter = 15000000;
static std::map<BString, KnownDevice> sKnown;
static std::set<BString> sSeen;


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
			BString key(path.Path());
			sSeen.insert(key);
			auto known = sKnown.find(key);
			if (known == sKnown.end() || (!known->second.certain
					&& system_time() - known->second.asked > kAskAgainAfter)) {
				DriveInfo info;
				const status_t status = IdentifyDrive(path.Path(), info);
				KnownDevice device = { status == B_OK, info, status == B_OK || status == B_BAD_TYPE,
					system_time() };
				if (known == sKnown.end())
					known = sKnown.insert({ key, device }).first;
				else
					known->second = device;
			}
			if (known->second.optical)
				drives.push_back(known->second.info);
		}
	}
}


std::vector<DriveInfo>
FindOpticalDrives()
{
	std::lock_guard<std::mutex> lock(sClaimLock);
	std::vector<DriveInfo> drives;
	sSeen.clear();
	Search("/dev/disk", drives);
	// a device that has gone is asked again if it comes back
	for (auto it = sKnown.begin(); it != sKnown.end();) {
		if (sSeen.count(it->first) == 0)
			it = sKnown.erase(it);
		else
			++it;
	}
	return drives;
}
