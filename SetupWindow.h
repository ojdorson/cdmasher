#ifndef SETUP_WINDOW_H
#define SETUP_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include <vector>

#include "DriveInfo.h"


class BButton;
class BStringView;
class WrappedText;


// A checklist of what CD Masher needs before it is worth ripping. Each row says what is
// recommended and why, can apply that on its own, or opens the place to choose differently.
class SetupWindow : public BWindow {
public:
								SetupWindow(const BMessenger& owner);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();
	virtual	void				WindowActivated(bool active);

private:
			void				_Refresh();
			void				_Install();
			void				_AddAttributes(bool all = false);
			void				_AddIndexes(bool all = false);
			void				_LookUpOffsets();
			void				_OffsetLookedUp(BMessage* message);

			BMessenger			fOwner;
			std::vector<DriveInfo>	fToLookUp;
			BString				fLookupReport;
			bool				fLookingUp;
			thread_id			fInstaller;
			BStringView*		fState[7];
			WrappedText*		fRecommended[7];
			BButton*			fInstall;
			BButton*			fAttributes;
			BButton*			fIndexes;
			BButton*			fAll;
			BStringView*		fAllNote;
};


#endif
