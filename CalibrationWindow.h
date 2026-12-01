#ifndef CALIBRATION_WINDOW_H
#define CALIBRATION_WINDOW_H


#include <Message.h>
#include <Messenger.h>
#include <Window.h>

#include "DriveInfo.h"


class BButton;
class BMenuField;
class BStringView;
class BTextControl;


const uint32 kMsgCalibrationShow = 'caSh';	// with the "drive" name to show, if any
// sent to the owner with "drive" name and "offset" int32, or no "offset" to forget it
const uint32 kMsgCalibrationSaved = 'caSv';


// Shows each optical drive and the read offset saved for it.
class CalibrationWindow : public BWindow {
public:
	// offsets holds an int32 per drive name, sources a string saying where from
								CalibrationWindow(const BMessenger& owner,
									const BMessage& offsets, const BMessage& sources);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_FillDrives();
			void				_ShowDrive();
			void				_CheckEntry();
			void				_Save(bool forget);
			void				_Store(const BString& name, const int32* offset,
									const BString& source);
			void				_LookUp();
			void				_LookedUp(BMessage* message);

			BMessenger			fOwner;
			BMessage			fOffsets;
			BMessage			fSources;
			bool				fBusy;
			BButton*			fLookUp;
			BStringView*		fCheck;
			std::vector<DriveInfo> fDrives;
			int32				fDrive;

			BMenuField*			fDriveMenu;
			BStringView*		fDetails;
			BTextControl*		fOffset;
			BStringView*		fMeaning;
			BStringView*		fState;
			BButton*			fSave;
			BButton*			fForget;
};


#endif
