#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Messenger.h>
#include <VolumeRoster.h>
#include <View.h>
#include <Window.h>

#include <atomic>
#include <map>
#include <set>
#include <vector>

#include "Disc.h"
#include "RipMonitor.h"
#include "DriveInfo.h"
#include "DiscAdvice.h"
#include "Record.h"
#include "SavedDisc.h"
#include "Settings.h"
#include "Sources.h"


class BButton;
class BCheckBox;
class BColumnListView;
class BMessageFilter;
class CheckColumn;
class BFilePanel;
class BMenu;
class BMenuBar;
class BMenuField;
class BMessageRunner;
class BRow;
class BStatusBar;
class BStringView;
class SummaryView;
class WrappedText;
class BTextControl;
class TrackWindow;
class CoverView;
class RipAnimation;
class BMessageRunner;


// the notification about tags that differ asks the app to open the window


// a cover that can be offered, and where it came from
struct CoverEntry {
	BString	id;		// a MusicBrainz release, a web address, or a file
	BString	label;
	int32	group;	// 0 Cover Art Archive, 1 iTunes, 2 Deezer, 3 Discogs, 4 folder
};


const uint32 kMsgSyncPanels = 'syPn';
const uint32 kMsgBusFree = 'bsFr';
const uint32 kMsgTrayRefused = 'trRf';

// What the panels share: the windows that belong to the whole app, not to one disc. Their
// messages come back to the main window, which passes them to the tab in front.
class DiscPanel;

struct PanelShared {
	std::vector<DiscPanel*>*	panels = NULL;	// every tab, in order
	BMessenger	window;
	BMessenger	preferences;
	BMessenger	library;
	BMessenger	setup;
	BMessenger	guide;
	bool		preferencesBuilding = false;	// on its own thread
	bool		preferencesWanted = false;		// to open when built
	int32		driveCount = 0;					// optical drives found; each has a tab
	BString		sentAway;						// a disc told to go to another drive
	BString		sentFrom;						// and the drive it leaves
	// a track several drives are being asked to read, to combine what each saw
	struct {
		bool			active = false;
		BString			discID;
		std::set<int32>	trackNumbers;
		BString			origin;				// the drive that read it last
		int32			drives = 0;			// drives whose reads of it are kept
	}			merge;
};


class DiscPanel : public BView {
public:
	// the drive's raw device, or empty for whichever has a disc; settle waits for Haiku to
	// name the tracks of a disc that was only just inserted
								DiscPanel(Settings& settings, PanelShared& shared,
									const BString& device, bool settle);
	virtual						~DiscPanel();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);
	virtual	status_t			GetSupportedSuites(BMessage* data);
	virtual	BHandler*			ResolveSpecifier(BMessage* message, int32 index,
									BMessage* specifier, int32 what, const char* property);

			void				WindowShown();
			void				SetDrive(const BString& device);
			// the drive's model name, what its tray holds, and whether it can pull the tray in
			void				SetDriveState(const BString& name, TrayCondition tray,
									bool canClose);
			void				ToggleAutoRip();
			void				SelectAllTracks();
			// a right-click at this screen point; true if it was on a track and is handled
			bool				TrackMenuAt(BPoint screen);
			MonitorRow			Snapshot() const;
			bool				Ripping() const { return fRipThread >= 0; }
			void				SetNickname(const BString& name) { fNickname = name; }
			void				StartQueuedRip();
			void				ToggleEject();
			bool				AutoRipOn() const;
			void				Eject() { _Eject(); }
			bool				EjectOn() const;
			const BString&		Drive() const { return fDriveChoice; }
			const BString&		DriveModel() const { return fDriveModel; }
			void				Selected(bool selected);
			void				CheckDiscStillThere();
			bool				Busy() const;		// ripping, or showing how a rip went
			// nothing in the drive, so a disc can be sent to it
			bool				CanReceiveDisc() const
									{ return fDisc.id.IsEmpty() && fTray != TRAY_HAS_DISC; }
			TrayCondition		Tray() const { return fTray; }
			void				SendDiscAway();
			bool				HasDisc() const;
			float				Progress() const;	// 0 to 1 while ripping, else -1
			BString				DiscTitle() const;
			bool				PrepareToQuit();
			void				NoteActivity(BMessage* message);
			void				BuildQueriesMenu(BMenuBar* menuBar);
			void				PostMessage(uint32 what);
			void				PostMessage(BMessage* message);

private:
			friend class MainWindow;
			bool				_HandleScript(BMessage* message);

private:
			void				_SetTargets(BView* parent);
			void				_BuildLayout();
			void				_ShowAbout();
			void				_StartCountdown();
			void				_StartCountdownIfSettled();
			void				_CountDown();
			void				_PauseAutoRip();
			void				_Eject();
			const char*			_EmptyText() const;
			bool				_AutoRipAllowed() const
									{ return fSettings.ripWhenInserted && fShared.driveCount <= 1; }
			void				_SpinUp();
			void				_Scan();
			bool				_AffectsChosenDrive(BMessage* message, int32 opcode);
			void				_ClearDisc(const char* status);
			void				_ShowMatch(int32 index);
			void				_UpdateMatchLabel();
			void				_ApplySaved();
			void				_SaveDecisions();
			void				_FindNewMatches(int32 source);
			void				_SwitchMatch(int32 step);
			bool				_ReadFields();
			void				_ApplyArtistChange();
			void				_RipAlertAnswered(int32 choice);
			void				_SourceArrived(BMessage* message);
			void				_ShowSource(int32 source);
			int32				_BestSource() const;
			void				_UpdateSources();
			void				_ReadCDText();
			bool				fCDTextAsked = false;

			bool				_SourceOn(int32 source) const;
			void				_FillTracks();
			void				_UpdateRow(int32 index);
			int32				_SelectedTrack() const;
			void				_ShowTrack();
			void				_SelectCover(const BString& releaseID);
			void				_StepCover(int32 step);
			void				_ShowCover(const BString& path);
			void				_RebuildCovers();
			void				_ChooseDefaultCover();
			void				_ApplyCoverHits(const BMessage* found);
			void				_FindMoreCovers();
			void				_OpenTrackWindow();
			void				_StepTrack(int32 step);
			void				_LoadCredits();
			void				_CreditsLoaded(BMessage* message);
			void				_UpdateFolders();
			void				_UpdatePreview();
			void				_UpdateControls();
			void				_ClickTrack(int32 index, int modifiersNow);
			void				_ChooseTracks(const std::vector<bool>& chosen, bool byDefault);
			void				_UpdateSummary();
			void				_ChooseFolder(int32 format);
			void				_SetFolder(int32 format, const entry_ref& ref);
			Format				_RowFormat(int32 row) const;
			void				_FillQualities();
			void				_HandleDrop(BMessage* message);
			bool				_PrepareFolders(const RipJob& job);
			bool				_CheckIndexes(const RipJob& job);
			void				_ShowLibrary();
			void				_ShowPreferences(bool welcome = false);
			void				_BuildPreferences(bool welcome);
			void				_SendPreferences();
			void				_ChooseLayoutFolder(uint32 what, const char* label);
			void				_CopyLayout(const entry_ref& ref);
			void				_ApplyLayoutBelow(const entry_ref& ref);
			bool				_CheckTools(const RipJob& job);
			void				_StartRip();
			void				_RipFinished(BMessage* message);
			void				_ShowStats();
			void				_ForgetDone();
			std::vector<BString> _MusicFolders() const;
			void				_AnimateRip(const BMessage* message);
			void				_AnimateEnd(const BMessage* message, bool canceled);
			void				_EjectAfterRip(const BString& outcome);
			void				_SaveSettings();
			void				_StartUpdateCheck(bool manual);
			void				_UpdateChecked(BMessage* message);

			Settings&			fSettings;		// shared by every panel
			PanelShared&		fShared;
			bool				fSettle;
			bool				fSelected = false;
			bool				fStarted = false;
			BString				fDriveModel;
			// what the end-of-rip question needs once it is answered
			struct {
				std::set<int32>	troubled;
				bool			canceled = false;
				bool			canRetry = false;
				bool			eject = false;
				BString			summary;
				bool			recover = false;
				bool			merge = false;
				int32			drives = 0;
			}					fAsk;
			bigtime_t			fLastProgress = 0;		// when the rip last reported anything
			bool				fStalled = false;
			bool				fRipRecovering = false;	// the rip under way recovers tracks
			class BGroupView*	fStruggle = NULL;		// offers another drive for a disc this one can't read
			class BStringView*	fStruggleText = NULL;
			bigtime_t			fSlowSince = 0;			// when reading last became very slow
			bigtime_t			fFastSince = 0;			// when reading last became fast again
			bool				fStruggleDismissed = false;
			bool				fChainDriveHadRead = false;	// the drive read the disc before the chain began
			BString				fChainHead;				// the banner for it: what happened, and what is happening
			BString				fChainSub;
			BString				fChainNote;				// why this go at the tracks is happening, shown with its progress
			bool				fOutcomeCurrent = false;	// the last rip is of the disc that is in now
			bool				fRipSession = false;	// the disc ripped here has stayed in since
			bool				fRecoveryChain = false;	// a disc being tried in a new drive: plain, careful, Recover
			bool				fPlainNext = false;		// the next go at chosen tracks is a plain read
			BString				fLastSummary;		// the status line's "Reading track 3, ..."
			BString				fNickname;			// what the drive's tab is called
			int					fBusHeld = -1;			// the controller this rip has to itself, or -1
			bool				fQueuedRip = false;		// Rip was pressed while the controller was busy
			BString				fArtistAnchor;		// the album artist before this run of edits
			BMessageRunner*		fArtistTimer = NULL;
			BString				fRipDriveLabel;		// the drive of the rip in progress, with firmware
			int32				fRipSpeed = 0;
			TrayCondition		fTray = TRAY_UNKNOWN;
			bool				fCanClose = true;
			BVolumeRoster		fVolumes;		// watches only while it exists
			Disc				fDisc;
			// every source's matches; fMatches are the shown source's
			std::vector<Album>	fSources[SOURCE_COUNT + 1];	// the last is SOURCE_SAVED
			SavedDisc			fSaved;			// what the person decided when they last ripped this disc
			bool				fSkipSaved = false;	// "Look up Album again" ignores it once
			BString				fSavedCover;	// its cover, until that one can be chosen
			int32				fNewBySource[SOURCE_COUNT] = {};	// matches not on offer when it was saved
			int32				fNewMatches = 0;
			int32				fSource = SOURCE_DISC;
			bool				fSourcePicked = false;	// by hand, for this disc
			std::vector<Album>	fMatches;
			Album				fAlbum;
			int32				fMatch;
			bool				fEdited;
			int32				fScanGeneration;

			std::vector<BString> fCovers;
			int32				fCover;
			BString				fCoverID;
			BString				fCoverPath;
			bool				fCoverPinned;
			bool				fCoverProbing = false;	// the sizes of the pictures are being measured
			bool				fCoverLoading;

			thread_id			fRipThread;
			std::atomic<bool>	fCancel;

			BTextControl*		fArtist;
			BTextControl*		fTitle;
			BTextControl*		fYear;
			BTextControl*		fReleased;
			BTextControl*		fGenre;
			BMenuField*			fGenrePick;
			BTextControl*		fDiscNumber;
			BTextControl*		fDiscCount;
			BCheckBox*			fCompilation;
			BMenuField*			fSourceMenu;
			BStringView*		fMatchLabel;
			BButton*			fPreviousMatch;
			BButton*			fNextMatch;
			CoverView*			fCoverView;
			RipAnimation*		fAnimation;
			BMessenger			fCoverWindow;
			bool				fRipAfterFolder = false;	// Rip once it is chosen
			BStringView*		fCoverInfo;
			std::set<BString>	fCreditsRequested;
			std::set<BString>	fCreditsPending;
			BColumnListView*	fTracks;
			CheckColumn*		fCheckColumn = NULL;
			bool				fByDefault = true;		// every track is chosen only by default
			int32				fAnchor = -1;			// the track a Shift-click extends from
			BMessageFilter*		fMenuFilter = NULL;
			BWindow*			fFilterWindow = NULL;
			std::vector<BRow*>	fRows;
			std::vector<BString> fStatuses;
			BTextControl*		fTrackTitle;
			BTextControl*		fTrackArtist;
			BTextControl*		fTrackComposer;
			// one group for lossy files, one for lossless
			static const int32	kRows = 2;
			BCheckBox*			fEnabled[kRows];
			BCheckBox*			fWav;			// also save uncompressed WAV files
			BCheckBox*			fImage;			// also save the whole disc as one file
			BMenuField*			fFormat[kRows];
			BMenuField*			fQuality;
			BStringView*		fPreview;
			BStringView*		fOutputLabel;
			BStringView*		fTrackInfo;
			float				fFormatWidths[2];
			TrackWindow*		fTrackWindow;
			std::vector<CoverEntry>	fCaaCovers;		// MusicBrainz releases with a cover
			std::vector<CoverEntry>	fWebCovers;		// iTunes, Deezer, Discogs
			std::vector<CoverEntry>	fFolderCovers;
			std::map<BString, BString>	fCoverLabels;	// where each cover came from
			std::map<BString, BMessage>	fCoverCache;	// searches already made
			BStatusBar*			fProgress;
			WrappedText*		fStatus;
			BStringView*		fStats;
			SummaryView*		fSummary;
			BStringView*		fLive;
			BStringView*		fLive2;		// the second line of live figures
			bool				fCheckingUpdate = false;
			BString				fDriveChoice;	// raw device of the drive this panel serves; empty for any
			BMessageRunner*		fClock;			// ticks while ripping
			bool				fScripted = false;		// a rip started by script asks nothing
			bool				fScriptReplace = false;	// and replaces files that exist
			std::vector<RetryEntry>	fRetry;			// failed encodes whose audio is kept
			BString				fRetryDisc;
			bool				fRipScripted = false;	// started through hey: no alerts at the end
			bool				fRetrying = false;		// the rip in progress is a retry
			BString				fLastRip;				// how the last rip went, for scripts
			BString				fLastRipAlbum;			// its title, for when another disc is in
			BString				fLastRipDisc;			// the disc it was of
			bool				fRipDone;		// the last rip succeeded as shown
			bigtime_t			fRipStarted;
			bigtime_t			fRipTime;
			double				fReadSpeed;
			int32				fCtdbState = 0;		// as fArState
			int32				fVerified = 0;		// tracks that matched either database
			int32				fChecked = 0;
			int32				fRepairedTracks = 0;	// mended with CTDB recovery data
			int32				fCtdbVerified = 0;	// tracks that matched CTDB, of fCtdbTotal
			int32				fCtdbTotal = 0;
			int32				fArState = 0;	// 0 not asked, 1 not in database, 2 lookup failed, 3 found
			int32				fArVerified = 0;
			int32				fArTotal = 0;
			int32				fArLowest = 0;	// the lowest confidence among the matches
			double				fEncodeSpeed;
			int32				fEncodeFormat;
			float				fReadPart = 0;			// of the track being read
			float				fAnimPart = 0;			// as the animation last saw it
			int32				fReadingIndex = -1;
			bool				fReadingDone = false;
			double				fReadingNow;
			double				fLatestEncode;
			int32				fLatestFormat;
			int32				fActiveEncoders;
			int32				fRipOffset = 0;
			BButton*			fRip;
			// the last rip's tracks, and what to read carefully when offered again
			std::vector<int32>	fRipped;
			std::set<int32>		fAgain;
			int32				fOffsetHint = 0;			// samples to add to the drive's offset, suggested
			// what an earlier try left on record, offered when its disc goes in
			dev_t				fDiscDevice = -1;			// the volume of the disc shown
			BString				fLibraryKey;			// the disc and release the library was checked for
			bool				fLibraryVerified = false;	// it is all there, and verified
			BString				fLibraryFolder;
			void				_CheckLibrary();
			int32				_LibraryGaps() const;
			void				_RipLibraryGaps();
			std::set<int32>		fLibraryHave;			// track numbers the library holds
			std::set<int32>		fLibraryGood;			// and those of them that verified
			bool				fLibraryDecided = false;	// the question about it was answered
			bool				fSessionDecided = false;	// the question about earlier tries was answered
			std::set<int32>		fSessionTracks;
			// what a rip that ended in trouble offers, where a window would stop the other tabs
			class BGroupView*	fNotice = NULL;
			class BStringView*	fNoticeText = NULL;
			class BStringView*	fNoticeSub = NULL;
			// the one strip: what is known of the disc, chosen by ChooseAdvice (DiscAdvice.h)
			class BButton*		fAdviceButton[3] = { NULL, NULL, NULL };
			class BButton*		fAdviceMore = NULL;
			std::vector<AdviceAction>	fAdviceActions;		// what the buttons do, in order
			AdviceFacts			fRipFacts;				// what the rip that just ended found
			bool				fAdviceAfterRip = false;	// the strip is about that rip
			bool				fLibraryChecked = false;
			int32				fLibraryMissingFormats = 0;
			BString				fLibraryMissingNames;
			BString				fLibrarySummary;
			bool				_UpdateAdvice(bool afterRip);
			bool				_DriveHasRead();
			bool				_TrackVerified(int32 index) const;
			void				_ShowChainBanner();
			bool				_ShowAdvice(const Advice& advice, const AdviceFacts& facts);
			void				_HideNotice();
			std::vector<BString>	fBannerTried;
			std::vector<DiscPanel*>	_FreeDrives() const;
			void				_ShowDriveMenu(uint32 what = 0, bool orJustStop = false);
			std::vector<TrackRecord>	fBannerRecords;
			void				_ShowRecordBanner();
			void				_HideRecordBanner();
			// a track being replaced by another release's copy of the same recording
			int32				fSubIndex = -1;
			BString				fSubPath;
			BString				fSubDescription;
			void				_StartSubstitute();
			std::set<int32>		fMergeIndices;			// tracks to read here for the merge
			bool				fMergeAsking = false;
			bool				fRecoverNext = false;	// the next rip recovers fAgain's tracks
			BString				fStage;			// of careful reading, while ripping
			BString				fDriveName;		// the drive the disc is in
			int32				fStageTrack;
			bigtime_t			fStageStart;
			BCheckBox*			fEject;
			BCheckBox*			fCareful;
			BCheckBox*			fAutoRip;
			BButton*			fEjectButton;
			bool				fDiscInserted = false;	// a volume appeared; not yet scanned
			int32				fAutoGeneration = 0;	// scan of a disc that may rip itself
			bool				fPreferredAnswered = false;	// found anything or not
			int32				fCountdown = 0;
			int32				fHeldSeconds = 0;		// waiting at zero for details
			BMessageRunner*		fCountdownClock = NULL;
			// checked just for a careful second pass, not as the saved choice
			bool				fCarefulForNow = false;
			bool				fRipCareful = false;
			// how much of each track has been read, and checked, in this rip
			std::vector<float>	fReadShare;
			std::vector<float>	fCheckShare;
			BString				fEjectedOutcome;	// kept on screen once the disc is out
			BButton*			fStop;
			BFilePanel*			fFolderPanel;
			BFilePanel*			fLayoutPanel;
};


// The window: the menus, and a tab for each drive that has a disc. The tab strip only shows
// when there is more than one. Messages the window has no use for go to the tab in front.
class DriveTabView;

struct DriveEntry {
	BString			device;
	BString			name;
	TrayCondition	tray = TRAY_UNKNOWN;
};

class MainWindow : public BWindow {
public:
								MainWindow();
	virtual						~MainWindow();
	virtual	void				Show();
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				MenusBeginning();
	virtual	void				FrameResized(float width, float height);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();
	virtual	void				DispatchMessage(BMessage* message, BHandler* target);
	// scripting with `hey`, in Scripting.cpp
	virtual	status_t			GetSupportedSuites(BMessage* data);
	virtual	BHandler*			ResolveSpecifier(BMessage* message, int32 index,
									BMessage* specifier, int32 what, const char* property);

private:
			BMenuBar*			_BuildMenus();
			DiscPanel*			_Current() const;
			DiscPanel*			_AddPanel(const BString& device, bool settle);
			void				_SyncPanels();
			void				_RemovePanel(DiscPanel* panel);
			void				_AddTab(DiscPanel* panel);
			void				_RemoveTab(int32 index, DiscPanel* panel);
			void				_Arrange();
			void				_UpdateTabs();
			void				_SyncDrivesMenu();
			BMenu*				fDrivesMenu = NULL;
			void				_ShowMonitor();
			void				_ShowDriveWidgets();
			void				_UpdateMonitor();
			BString				_DriveLabel(const BString& device) const;

			Settings			fSettings;
			PanelShared			fShared;
			DriveTabView*		fTabView;
			std::vector<DiscPanel*>	fPanels;		// in tab order
			std::vector<DriveEntry>	fDrives;
			std::map<BString, int32>	fMisses;	// looks in a row that a drive was not found
			bool				fDriveListBusy = false;
			BVolumeRoster		fVolumes;		// watches only while it exists
			BMessageRunner*		fClock = NULL;
			class UnverifiedWindow*	fUnverified = NULL;
			BMessageRunner*		fStartupChecks = NULL;
			std::vector<TrackRecord>	fOldRecords;	// offered for removal
			bool				fRecheckForced = false;
			RipMonitor*			fMonitor = NULL;
			DriveWidgetsWindow*	fDriveWidgets = NULL;
			bool				fSyncPending = false;
			bigtime_t			fLastEvent = 0;
			int32				fTicks = 0;
			bool				fForwarding = false;
};


#endif
