#ifndef DRIVE_PAGE_H
#define DRIVE_PAGE_H


#include <GroupView.h>
#include <Message.h>
#include <Messenger.h>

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


// The Drive tab of Preferences: each optical drive's read offset and how it reads.
// Changes apply at once.
class DrivePage : public BGroupView {
public:
	// offsets holds an int32 per drive name, sources a string saying where from; the
	// choice holds a bool per drive, and the default stands for a drive with none
								DrivePage(const BMessenger& owner, const BMessage& offsets,
									const BMessage& sources, const BMessage& warmUpChoices,
									bool warmUpDefault, bool careful);

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			// the offset in the field is the saved one: it's kept when Return is
			// pressed, another drive is chosen, or the window is left or closed
			void				Commit();
			void				SetCareful(bool careful);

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

			BMessenger			fOwner;
			BMessage			fOffsets;
			BMessage			fSources;
			BMessage			fWarmUpChoices;
			bool				fWarmUpDefault;
			BCheckBox*			fWarmUp;
			BCheckBox*			fCareful;
			bool				fBusy;
			BButton*			fLookUp;
			BButton*			fRefresh;
			std::vector<DriveInfo> fDrives;
			int32				fDrive;

			BMenuField*			fDriveMenu;
			BStringView*		fDetails;
			BTextControl*		fOffset;
			WrappedText*		fState;
};


#endif
