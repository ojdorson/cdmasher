#ifndef DRIVE_PAGE_H
#define DRIVE_PAGE_H


#include <GroupView.h>
#include <Message.h>
#include <Messenger.h>

#include <atomic>
#include <map>
#include <memory>
#include <vector>

#include "DriveInfo.h"


class BButton;
class BCheckBox;
class BMenuField;
class BStringView;
class BTextControl;
class WrappedText;


// sent to the owner with "drive" name and "offset" int32, or no "offset" to forget it
const uint32 kMsgDriveOffset = 'drOf';
// sent to the owner when a reading option changes: "drive" name, "warm up" bool, and "careful" bool, which isn't per drive
const uint32 kMsgDriveOptions = 'drOp';
// sent to the owner with "drive" name and "label": what the person calls the drive, or empty
const uint32 kMsgDriveName = 'drNm';
// sent to the owner with "drive" name, "speed" int32 (0 for the drive's default) and, after a
// calibration, "calibration" text: the read speed chosen for the drive
const uint32 kMsgDriveSpeed = 'drSp';
// sent to the owner when a drive report is asked for: it covers every drive
const uint32 kMsgDrivesReport = 'drRp';


// The Drive tab of Preferences: each optical drive's read offset and how it reads.
// Changes apply at once.
class DrivePage : public BGroupView {
public:
	// offsets holds an int32 per drive name, sources a string saying where from; the
	// choice holds a bool per drive, and the default stands for a drive with none
								DrivePage(const BMessenger& owner, const BMessage& offsets,
									const BMessage& names, const BMessage& sources, const BMessage& warmUpChoices,
									bool warmUpDefault, bool careful);

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			// the offset in the field is the saved one: it's kept when Return is
			// pressed, another drive is chosen, or the window is left or closed
			void				Commit();
			void				SetCareful(bool careful);
			// shows this drive (its raw device path), now or once the drives are listed
			void				SelectDevice(const BString& device);

private:
			void				_FillDrives();
			void				_ShowDrives(std::vector<DriveInfo>* drives);
			void				_ShowDrive();
			void				_CheckEntry();
			void				_ShowState();
			void				_SetState(const char* text);
			void				_Store(const BString& name, const int32* offset,
									const BString& source);
			void				_LookUp();
			void				_LookedUp(BMessage* message);
			void				_ShowOptions();
			void				_OptionChanged();
			void				_SpeedChosen(int32 speed);
			void				_Calibrate();
			void				_Calibrated(BMessage* message);
			void				_Detect();
			void				_Detected(BMessage* message);
			void				_CalibrationProgress(BMessage* message);
			bool				_Running(const BString& device) const;
			void				_SetCalibrationText(const char* text);
			void				_StoreWarmUp(const BString& name, bool warmUp);

			BMessenger			fOwner;
			BString				fWantedDevice;
			BMessage			fOffsets;
			BMessage			fNames;
			BMessage			fSources;
			BMessage			fWarmUpChoices;
			bool				fWarmUpDefault;
			BCheckBox*			fWarmUp;
			bool				fBusy;
			BButton*			fLookUp;
			BButton*			fDetect;
			BButton*			fRefresh;
			BButton*			fReport;
			std::vector<DriveInfo> fDrives;
			int32				fDrive;

			BMenuField*			fDriveMenu;
			BStringView*		fDetails;
			BTextControl*		fOffset;
			BTextControl*		fName;
			BMenuField*			fSpeed;
			BButton*			fCalibrate;
			WrappedText*		fCalibration;
			BButton*			fSeeCalibration;
			// calibrations under way, one for each drive that has one, by raw device
			struct Run {
				std::shared_ptr<std::atomic<bool> >	stop;
				BString								progress;
			};
			std::map<BString, Run>	fRuns;
			WrappedText*		fState;
};


#endif
