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
class DrivePage;


// sent to the owner
const uint32 kMsgPrefsChooseFolder = 'prCf';	// "format" int32
const uint32 kMsgPrefsIndexes = 'prIx';
const uint32 kMsgPrefsChooseModel = 'prMd';
const uint32 kMsgPrefsApplyNew = 'prAp';		// "be:value" from the checkbox
const uint32 kMsgPrefsCueSheet = 'prCu';		// likewise
const uint32 kMsgPrefsTagSync = 'prTs';			// "mode" int32: 0 ask, 1 update, 2 never
const uint32 kMsgPrefsAlbumLog = 'prAl';		// likewise
// "preferred" source, "gnudb", "email"; "ask now" once gnudb is ready to be asked
const uint32 kMsgPrefsLookup = 'prSr';
// The Drive tab sends kMsgDriveOffset and kMsgDriveOptions (see DrivePage.h).

// sent by the owner
// "folder" strings, one per format; "layout source" and "apply layout"; "careful", "cue sheet" and "album log", "tag sync" mode;
// lookup settings, as in kMsgPrefsLookup
const uint32 kMsgPrefsUpdate = 'prUp';
const uint32 kMsgPrefsShow = 'prSh';


// Everything that's set up once, on tabs. Settings take effect as they're
// changed. It also greets the first launch.
class PreferencesWindow : public BWindow {
public:
								PreferencesWindow(const BMessenger& owner, bool welcome,
									const BMessage& offsets, const BMessage& sources,
									const BMessage& warmUpChoices, bool warmUpDefault, bool careful);

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			BView*				_FoldersPage();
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
			DrivePage*			fDrivePage;
			BStringView*		fIndexes;
			BStringView*		fAttributes;
			BStringView*		fLayout;
			BCheckBox*			fApplyLayout;
			BCheckBox*			fCueSheet;
			BMenuField*			fTagSync;
			BCheckBox*			fAlbumLog;
			BStringView*		fTools[8];
			BButton*			fInstall;
};


#endif
