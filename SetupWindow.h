#ifndef SETUP_WINDOW_H
#define SETUP_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "Ripper.h"


class BButton;
class BCheckBox;
class BStringView;


// sent to the owner
const uint32 kMsgSetupChooseFolder = 'suCf';	// "format" int32
const uint32 kMsgSetupIndexes = 'suIx';
const uint32 kMsgSetupChooseModel = 'suMd';
const uint32 kMsgSetupApplyNew = 'suAp';		// "be:value" from the checkbox
// sent by the owner
const uint32 kMsgSetupFolders = 'suFo';			// "folder" strings, one per format
const uint32 kMsgSetupShow = 'suSh';


// A checklist of what CD Masher needs. Nothing changes until a button is used.
class SetupWindow : public BWindow {
public:
								SetupWindow(const BMessenger& owner);

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			void				_Refresh();
			void				_Install();

			BMessenger			fOwner;
			thread_id			fInstaller;
			BStringView*		fTools[8];
			BButton*			fInstall;
			BStringView*		fFolders[FORMAT_COUNT];
			BStringView*		fIndexes;
			BStringView*		fAttributes;
			BStringView*		fLayout;
			BCheckBox*			fApplyLayout;
};


#endif
