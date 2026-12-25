#ifndef PREFERENCES_WINDOW_H
#define PREFERENCES_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

class BTabView;

#include "Ripper.h"


class BButton;
class BCheckBox;
class BMenuField;
class BTextControl;
class BStringView;
class BView;
class DrivePage;
class NamesPage;


// sent to the owner
const uint32 kMsgPrefsChooseFolder = 'prCf';	// "format" int32
const uint32 kMsgPrefsIndexes = 'prIx';
const uint32 kMsgPrefsChooseModel = 'prMd';
const uint32 kMsgPrefsApplyNew = 'prAp';		// "be:value" from the checkbox
const uint32 kMsgPrefsCueSheet = 'prCu';		// likewise
// any of: careful, eject, autorip, image, id3v1, extra tags, both names, cue sheet, album log, accuraterip,
// ctdb, save cover (bool); mp3 cover, lossless cover (int32 edge)
const uint32 kMsgPrefsSet = 'prSt';
const uint32 kMsgPrefsClear = 'prCl';	// empties the folders and the Tracker layout
const uint32 kMsgPrefsAlbumLog = 'prAl';		// likewise
const uint32 kMsgPrefsAccurateRip = 'prAr';	// "be:value"
const uint32 kMsgPrefsCTDB = 'prCd';	// "be:value"
const uint32 kMsgPrefsCTDBRepair = 'prCr';	// "be:value"
const uint32 kMsgPrefsRecheck = 'prRk';		// "be:value"
const uint32 kMsgPrefsReplayGain = 'prRg';
const uint32 kMsgPrefsExtraTags = 'prXt';		// likewise
const uint32 kMsgPrefsBothNames = 'prBn';		// likewise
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
									const BMessage& offsets, const BMessage& names,
									const BMessage& sources,
									const BMessage& warmUpChoices, bool warmUpDefault, bool careful);

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			BView*				_RippingPage();
			BMenuField*			_ChoiceField(const char* key);
			BView*				_LibraryPage();
			BView*				_ArtworkPage();
			BMenuField*			_EdgeField(const char* key, const char* label,
									const int32* values, const char* const* labels, int32 count);
			BView*				_RestoreButtons(int32 tab);
			void				_Restore(int32 tab, bool defaults);
			BView*				_LookupPage();
			void				_SendLookup(bool askNow);
			BView*				_VerificationPage();
			BView*				_GenresPage();
			void				_Update(BMessage* message);

			BMessenger			fOwner;
			BTabView*			fTabs;
			BMessage			fOpened;
			BStringView*		fFolders[FORMAT_COUNT];
			BMenuField*			fPreferred;
			BCheckBox*			fUseGnudb;
			BCheckBox*			fUseMusicBrainz;
			BCheckBox*			fUseCDText;
			BCheckBox*			fUseHaiku;
			BTextControl*		fEmail;
			BStringView*		fGnudbState;
			BString				fSentLookup;
			DrivePage*			fDrivePage;
			NamesPage*			fNames;
			BStringView*		fLayout;
			BCheckBox*			fApplyLayout;
			BCheckBox*			fCueSheet;
			BCheckBox*			fAlbumLog;
			BCheckBox*			fExtraTags;
			BCheckBox*			fReplayGain;
			BCheckBox*			fBothNames;
			BCheckBox*			fAccurateRip;
			BCheckBox*			fCTDB;
			BCheckBox*			fCTDBRepair;
			BCheckBox*			fRecheck;
			BCheckBox*			fAutoRipBox;
			BView*				fAutoRipNote;
			BCheckBox*			fCarefulBox;
			BCheckBox*			fEjectBox;
			BCheckBox*			fImageBox;
			BCheckBox*			fSaveCover;
			BMenuField*			fID3;
			BCheckBox*			fLosslessBox;
			BCheckBox*			fLossyBox;
			BMenuField*			fLosslessFormat;
			BMenuField*			fLossyFormat;
			BMenuField*			fQuality;
			BString				fQualityLabels;
			BMenuField*			fLosslessCover;
			BMenuField*			fMP3Cover;
			BMenuField*			fCoverQuality;
			BMenuField*			fCoverLimit;
			BMenuField*			fCoverPreferred;
			BCheckBox*			fCoverCAA;
			BCheckBox*			fCoverITunes;
			BCheckBox*			fCoverDeezer;
			BCheckBox*			fCoverDiscogs;
			BCheckBox*			fDiscogsInfo;
			BCheckBox*			fGenreList;
			BCheckBox*			fUpdates;
			BCheckBox*			fCoverFolder;
			BTextControl*		fDiscogsToken;
			BButton*			fDiscogsPage;
			BTextControl*		fCoverName;
};


#endif
