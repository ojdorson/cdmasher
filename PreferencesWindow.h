#ifndef PREFERENCES_WINDOW_H
#define PREFERENCES_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "Ripper.h"


class BButton;
class BCheckBox;
class BMenuField;
class BTextControl;
class BStringView;
class BView;


// sent to the owner
const uint32 kMsgPrefsChooseFolder = 'prCf';	// "format" int32
const uint32 kMsgPrefsIndexes = 'prIx';
const uint32 kMsgPrefsChooseModel = 'prMd';
const uint32 kMsgPrefsApplyNew = 'prAp';		// "be:value" from the checkbox
const uint32 kMsgPrefsWarmUp = 'prWu';			// likewise
const uint32 kMsgPrefsDirectRead = 'prDr';		// likewise
const uint32 kMsgPrefsDrive = 'prDv';			// "drive" name, from the Drive menu
const uint32 kMsgPrefsCalibrate = 'prCa';		// the full Drive Calibration window
// "preferred" source, "gnudb", "email"; "ask now" once gnudb is ready to be asked
const uint32 kMsgPrefsLookup = 'prSr';
// A looked-up offset goes to the owner as kMsgCalibrationSaved.

// sent by the owner
// "folder" strings, one per format; "layout source" and "apply layout"; "warm up" and "direct read";
// "drives" names, the chosen "drive" and its "warm up" and "direct read", and
// "offset" with its "offset source" once one is saved; and the
// lookup settings, as in kMsgPrefsLookup
const uint32 kMsgPrefsUpdate = 'prUp';
const uint32 kMsgPrefsShow = 'prSh';


// Everything that's set up once, on tabs. Settings take effect as they're
// changed. It also greets the first launch.
class PreferencesWindow : public BWindow {
public:
								PreferencesWindow(const BMessenger& owner, bool welcome);

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			BView*				_FoldersPage();
			BView*				_DrivePage();
			BView*				_LookupPage();
			void				_SendLookup(bool askNow);
			BView*				_LibraryPage();
			BView*				_ToolsPage();
			void				_Update(BMessage* message);
			void				_Refresh();
			void				_Install();

			BMessenger			fOwner;
			thread_id			fInstaller;
			BStringView*		fFolders[FORMAT_COUNT];
			BMenuField*			fPreferred;
			BCheckBox*			fUseGnudb;
			BTextControl*		fEmail;
			BStringView*		fGnudbState;
			BString				fSentLookup;
			BMenuField*			fDrive;
			BString				fSelectedDrive;
			BStringView*		fOffset;
			BStringView*		fIndexes;
			BStringView*		fAttributes;
			BStringView*		fLayout;
			BCheckBox*			fApplyLayout;
			BCheckBox*			fWarmUp;
			BCheckBox*			fDirectRead;
			BStringView*		fTools[8];
			BButton*			fInstall;
};


#endif
