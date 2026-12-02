#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Messenger.h>
#include <VolumeRoster.h>
#include <Window.h>

#include <atomic>
#include <set>

#include "Disc.h"
#include "Settings.h"
#include "Sources.h"


class BButton;
class BCheckBox;
class BColumnListView;
class BFilePanel;
class BMenuField;
class BMessageRunner;
class BRow;
class BStatusBar;
class BStringView;
class BTextControl;
class CoverView;
class RipAnimation;
class BMessageRunner;


// the notification about tags that differ asks the app to open the window
const uint32 kMsgOpenTagSync = 'tgSy';


class MainWindow : public BWindow {
public:
								MainWindow();
	virtual	void				Show();
	virtual						~MainWindow();

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();
	virtual	void				DispatchMessage(BMessage* message, BHandler* target);

private:
			void				_BuildLayout();
			void				_ShowAbout();
			void				_StartCountdown();
			void				_StartCountdownIfSettled();
			void				_CountDown();
			void				_PauseAutoRip();
			void				_Eject();
			void				_SpinUp();
			void				_Scan();
			void				_ClearDisc(const char* status);
			void				_ShowMatch(int32 index);
			void				_SwitchMatch(int32 step);
			bool				_ReadFields();
			void				_SourceArrived(BMessage* message);
			void				_ShowSource(int32 source);
			int32				_BestSource() const;
			void				_UpdateSources();
			void				_FillTracks();
			void				_UpdateRow(int32 index);
			int32				_SelectedTrack() const;
			void				_ShowTrack();
			void				_SelectCover(const BString& releaseID);
			void				_StepCover(int32 step);
			void				_ShowCover(const BString& path);
			void				_ShowCoverSizes(const BMessage* sizes);
			void				_LoadCredits();
			void				_CreditsLoaded(BMessage* message);
			void				_UpdateFolders();
			void				_UpdatePreview();
			void				_UpdateControls();
			void				_ChooseFolder(int32 format);
			void				_SetFolder(int32 format, const entry_ref& ref);
			Format				_RowFormat(int32 row) const;
			void				_FillQualities();
			void				_ShowLossyFormat();
			void				_HandleDrop(BMessage* message);
			bool				_PrepareFolders(const RipJob& job);
			bool				_CheckIndexes(const RipJob& job);
			void				_ShowLibrary();
			void				_ShowPreferences(bool welcome = false);
			void				_SendPreferences();
			void				_ChooseLayoutFolder(uint32 what, const char* label);
			void				_CopyLayout(const entry_ref& ref);
			void				_ApplyLayoutBelow(const entry_ref& ref);
			bool				_CheckTools(const RipJob& job);
			void				_StartRip();
			void				_RipFinished(BMessage* message);
			void				_ShowStats();
			void				_ForgetDone();
			void				_BuildQueriesMenu(BMenuBar* menuBar);
			void				_StartTagCheck();
			void				_TagCheckDone(BMessage* message);
			void				_ShowTagSync();
			std::vector<BString> _MusicFolders() const;
			void				_AnimateRip(const BMessage* message);
			void				_AnimateEnd(const BMessage* message, bool canceled);
			void				_EjectAfterRip(const BString& outcome);
			void				_SaveSettings();

			Settings			fSettings;
			BVolumeRoster		fVolumes;		// watches only while it exists
			Disc				fDisc;
			// every source's matches; fMatches are the shown source's
			std::vector<Album>	fSources[SOURCE_COUNT];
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
			bool				fCoverLoading;

			thread_id			fRipThread;
			std::atomic<bool>	fCancel;
			thread_id			fTagCheckThread;
			std::atomic<bool>	fTagCheckCancel;

			BTextControl*		fArtist;
			BTextControl*		fTitle;
			BTextControl*		fYear;
			BTextControl*		fReleased;
			BTextControl*		fGenre;
			BTextControl*		fDiscNumber;
			BTextControl*		fDiscCount;
			BCheckBox*			fCompilation;
			BMenuField*			fSourceMenu;
			BStringView*		fMatchLabel;
			BStringView*		fReleaseLabel;
			BButton*			fPreviousMatch;
			BButton*			fNextMatch;
			CoverView*			fCoverView;
			RipAnimation*		fAnimation;
			BMessenger			fCoverWindow;
			BMessenger			fLibraryWindow;
			BMessenger			fPreferencesWindow;
			bool				fRipAfterFolder = false;	// Rip once it is chosen
			BStringView*		fCoverInfo;
			BMenuField*			fMP3CoverSize;
			BMenuField*			fLosslessCoverSize;
			BCheckBox*			fSaveCover;
			std::set<BString>	fCreditsRequested;
			std::set<BString>	fCreditsPending;
			BButton*			fPreviousCover;
			BButton*			fNextCover;
			BColumnListView*	fTracks;
			std::vector<BRow*>	fRows;
			std::vector<BString> fStatuses;
			BTextControl*		fTrackTitle;
			BTextControl*		fTrackArtist;
			BTextControl*		fTrackComposer;
			// one group for lossy files, one for lossless
			static const int32	kRows = 2;
			BCheckBox*			fEnabled[kRows];
			BMenuField*			fFormat[kRows];
			BMenuField*			fQuality;
			BMenuField*			fTags;
			BStringView*		fPreview;
			BStatusBar*			fProgress;
			BStringView*		fStatus;
			BStringView*		fStats;
			BMessageRunner*		fClock;			// ticks while ripping
			bool				fRipDone;		// the last rip succeeded as shown
			bigtime_t			fRipStarted;
			bigtime_t			fRipTime;
			double				fReadSpeed;
			double				fEncodeSpeed;
			int32				fEncodeFormat;
			double				fReadingNow;
			double				fLatestEncode;
			int32				fLatestFormat;
			int32				fActiveEncoders;
			int32				fRipOffset = 0;
			BButton*			fRip;
			// the last rip's tracks, and what to read carefully when offered again
			std::vector<int32>	fRipped;
			std::set<int32>		fAgain;
			BString				fStage;			// of careful reading, while ripping
			BString				fDriveName;		// the drive the disc is in
			BMessenger			fTagSyncWindow;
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


#endif
