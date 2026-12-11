#include "MainWindow.h"

#include <future>
#include <thread>
#include "AccurateRip.h"
#include "Tray.h"

#include <AboutWindow.h>
#include <Autolock.h>
#include <fs_attr.h>
#include <Node.h>
#include <Alert.h>
#include <Application.h>
#include <Bitmap.h>
#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <ControlLook.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FilePanel.h>
#include <StringForSize.h>
#include <LayoutBuilder.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Notification.h>
#include <Url.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <StatusBar.h>
#include <StringList.h>
#include <GroupView.h>
#include <SpaceLayoutItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <TranslationUtils.h>
#include <Volume.h>
#include <VolumeRoster.h>
#include <NodeMonitor.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <math.h>
#include <map>

#include "DrivePage.h"
#include "CarefulReader.h"
#include "CoverView.h"
#include "QueryFile.h"
#include "RipAnimation.h"
#include "RipLog.h"
#include "UserGuideWindow.h"
#include "DriveInfo.h"
#include "CoverWindow.h"
#include "Layout.h"
#include "LibraryWindow.h"
#include "Setup.h"
#include "Update.h"
#include "Version.h"
#include "SetupWindow.h"
#include "PreferencesWindow.h"
#include "Lookup.h"
#include "NamesPage.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


enum {
	kMsgScan = 'scan',
	kMsgDiscFound = 'dscF',
	kMsgReleases = 'rels',
	kMsgCoverReady = 'cvrR',
	kMsgCredits = 'crdt',
	kMsgCoverCandidates = 'cvCd',
	kMsgLibrary = 'lbry',
	kMsgOpenPantry = 'opPn',
	kMsgPreferences = 'stup',
	kMsgDeskbar = 'dskb',
	kMsgDesktop = 'dsktp',
	kMsgUserGuide = 'usGd',
	kMsgUpdateCheck = 'upCk',
	kMsgUpdateNow = 'upNw',
	kMsgUpdateResult = 'upRs',
	kMsgFirstRun = 'frst',
	kMsgSetup = 'stpW',
	kMsgClock = 'tick',
	kMsgRipAgain = 'ripA',
	kMsgEjected = 'ejcd',
	kMsgShowLogs = 'shLg',
	kMsgQuery = 'qury',
	kMsgApplyLayout = 'lyAp',
	kMsgModelChosen = 'lyMd',
	kMsgTargetChosen = 'lyTg',
	kMsgPreviousMatch = 'mPrv',
	kMsgNextMatch = 'mNxt',
	kMsgPreviousCover = 'cPrv',
	kMsgNextCover = 'cNxt',
	kMsgEdited = 'edit',
	kMsgTrackSelected = 'tSel',
	kMsgTrackEdited = 'tEdt',
	kMsgToggleTrack = 'tTgl',
	kMsgOpenTrack = 'tOpn',
	kMsgTrackPrevious = 'tPrv',
	kMsgTrackNext = 'tNxt',
	kMsgRipClicked = 'rClk',
	kMsgOutputChanged = 'outC',
	kMsgFormat = 'fmtC',
	kMsgSource = 'srcP',
	kMsgLookupDone = 'lkDn',
	kMsgCountdown = 'cntD',
	kMsgEjectDisc = 'ejDs',
	kMsgRetryEncodes = 'rtry',
	kMsgOtherMatches = 'oMat',
	kMsgFolderChosen = 'fldC',
	kMsgSetupPrefs = 'stPf',
	kMsgPrefsBuilt = 'prBt',
	kMsgRip = 'rip!',
	kMsgStop = 'stop'
};

enum {
	kColumnRip = 0,
	kColumnNumber,
	kColumnTitle,
	kColumnArtist,
	kColumnComposer,
	kColumnLength,
	kColumnStatus,
	kColumnISRC
};

struct Quality {
	const char*	label;
	const char*	argument;
};

// best first, which is also each format's default
static const Quality kMP3Qualities[] = {
	{ B_TRANSLATE_MARK("V0 · best · ~245 kbps"), "-V 0" },
	{ B_TRANSLATE_MARK("320 kbps · largest files"), "-b 320" },
	{ B_TRANSLATE_MARK("V2 · high · ~190 kbps"), "-V 2" },
	{ B_TRANSLATE_MARK("V4 · smaller · ~165 kbps"), "-V 4" }
};
static const Quality kAACQualities[] = {
	{ B_TRANSLATE_MARK("256 kbps: best"), "-b:a 256k" },
	{ B_TRANSLATE_MARK("192 kbps: high"), "-b:a 192k" },
	{ B_TRANSLATE_MARK("128 kbps: smaller"), "-b:a 128k" }
};
static const Quality kVorbisQualities[] = {
	{ B_TRANSLATE_MARK("q8: best, about 256 kbps"), "-q:a 8" },
	{ B_TRANSLATE_MARK("q6: high, about 192 kbps"), "-q:a 6" },
	{ B_TRANSLATE_MARK("q5: smaller, about 160 kbps"), "-q:a 5" }
};
static const Quality kOpusQualities[] = {
	{ B_TRANSLATE_MARK("192 kbps: best"), "-b:a 192k" },
	{ B_TRANSLATE_MARK("160 kbps: high"), "-b:a 160k" },
	{ B_TRANSLATE_MARK("128 kbps: smaller"), "-b:a 128k" },
	{ B_TRANSLATE_MARK("96 kbps: smallest"), "-b:a 96k" }
};


static const Quality*
Qualities(Format format, int32& count)
{
	switch (format) {
		case FORMAT_AAC:
			count = B_COUNT_OF(kAACQualities);
			return kAACQualities;
		case FORMAT_VORBIS:
			count = B_COUNT_OF(kVorbisQualities);
			return kVorbisQualities;
		case FORMAT_OPUS:
			count = B_COUNT_OF(kOpusQualities);
			return kOpusQualities;
		default:
			count = B_COUNT_OF(kMP3Qualities);
			return kMP3Qualities;
	}
}


// rough output rates in bytes per second, for the free space check
static const off_t kRates[FORMAT_COUNT] = { 40000, 125000, 125000, 34000, 34000, 26000,
	125000 };

// the pause before a newly inserted disc rips itself
static const int32 kAutoRipSeconds = 10;
// and how much longer it may wait for composers or a cover
static const int32 kAutoRipPatience = 60;

static const Format kLossyFormats[] = { FORMAT_MP3, FORMAT_AAC, FORMAT_VORBIS, FORMAT_OPUS };
static const Format kLosslessFormats[] = { FORMAT_FLAC, FORMAT_ALAC };




// clicking a check mark includes or skips that track
class CheckColumn : public BStringColumn {
public:
	CheckColumn(const char* title, float width)
		:
		BStringColumn(title, width, width, width * 2, B_TRUNCATE_END, B_ALIGN_CENTER)
	{
		SetWantsEvents(true);
	}

	virtual void MouseDown(BColumnListView* parent, BRow* row, BField* field,
		BRect fieldRect, BPoint point, uint32 buttons)
	{
		if (buttons == B_PRIMARY_MOUSE_BUTTON) {
			BMessage message(kMsgRipClicked);
			message.AddPointer("row", row);
			parent->Window()->PostMessage(&message);
		}
	}
};


struct ScanRequest {
	BMessenger	target;
	int32		generation;
	BString		gnudbEmail;		// empty unless gnudb is on
	bool		useMusicBrainz = true;
	bool		useCDText = true;
	bool		useDiscogs = false;	// on, and the token is set
};


// gives the window one source's matches
static void
SendMatches(const ScanRequest& request, uint32 what, int32 source, status_t status,
	std::vector<Album>* matches)
{
	BMessage message(what);
	message.AddInt32("generation", request.generation);
	message.AddInt32("source", source);
	message.AddInt32("status", status);
	message.AddPointer("releases", matches);
	if (request.target.SendMessage(&message) != B_OK)
		delete matches;
}


// Reading the disc and asking the network both take a while, so neither runs on
// the window thread.
// With CDMASHER_TRACE set, notes how long each step of the disc scan took.
static void
TraceScan(const char* step)
{
	static const bigtime_t start = system_time();
	if (getenv("CDMASHER_TRACE") == NULL)
		return;
	FILE* file = fopen("/tmp/cdm-trace.txt", "a");
	if (file == NULL)
		return;
	fprintf(file, "scan: %6d ms  %s\n", (int)((system_time() - start) / 1000), step);
	fclose(file);
}


static int32
ScanThread(void* data)
{
	ScanRequest* request = static_cast<ScanRequest*>(data);
	TraceScan("start");

	Disc* disc = new Disc;
	status_t status = FindDisc(*disc);
	// only as the app opens, so a disc unmounted on purpose stays that way
	if (status == B_ENTRY_NOT_FOUND && request->generation == 1 && MountAudioCD())
		status = FindDisc(*disc);
	if (status == B_OK) {
		DriveInfo holder;
		if (IdentifyDrive(disc->device, holder) == B_OK)
			disc->driveName = holder.Name();
	}
	Disc copy = *disc;
	TraceScan("disc read");

	BMessage found(kMsgDiscFound);
	found.AddInt32("generation", request->generation);
	found.AddInt32("status", status);
	found.AddPointer("disc", disc);
	if (request->target.SendMessage(&found) != B_OK)
		delete disc;

	if (status == B_OK) {
		// The drive is read for the barcode (quick unless the disc is still spinning up) and
		// then the disc's own text (the drive takes seconds), while the network is asked; the
		// barcode only ranks the releases, so nothing waits for the text.
		std::promise<BString> barcodePromise;
		std::future<BString> barcodeFuture = barcodePromise.get_future();
		std::thread reading([&] {
			barcodePromise.set_value(ReadDiscBarcode(copy));
			TraceScan("barcode read");
			std::vector<Album>* own = new std::vector<Album>;
			status_t answer = request->useCDText ? ReadCDText(copy, *own) : B_ENTRY_NOT_FOUND;
			SendMatches(*request, kMsgOtherMatches, SOURCE_CDTEXT, answer, own);
			TraceScan("cd-text read");
		});
		std::thread gnudb;
		if (!request->gnudbEmail.IsEmpty()) {
			gnudb = std::thread([&] {
				std::vector<Album>* found = new std::vector<Album>;
				status_t answer = LookUpGnudb(copy, request->gnudbEmail, *found);
				SendMatches(*request, kMsgOtherMatches, SOURCE_GNUDB, answer, found);
			});
		}

		std::vector<Album>* matches = new std::vector<Album>;
		status_t result = request->useMusicBrainz ? LookUpReleases(copy, *matches)
			: B_ENTRY_NOT_FOUND;
		TraceScan("musicbrainz done");
		copy.barcode = barcodeFuture.get();
		RankByDisc(*matches, copy.barcode);
		// Discogs is searched by barcode and by names, so it borrows the best name found
		Album named = copy.info;
		if (!matches->empty())
			named = matches->front();
		SendMatches(*request, kMsgReleases, SOURCE_MUSICBRAINZ, result, matches);

		if (request->useDiscogs) {
			matches = new std::vector<Album>;
			result = LookUpDiscogs(named.artist, named.title, copy.barcode,
				AccurateRipTrackCount(copy.offsets, copy.firstTrack), *matches);
			SendMatches(*request, kMsgOtherMatches, SOURCE_DISCOGS, result, matches);
		}
		TraceScan("discogs done");
		reading.join();
		if (gnudb.joinable())
			gnudb.join();
		TraceScan("all done");
		BMessage lookedUp(kMsgLookupDone);
		lookedUp.AddInt32("generation", request->generation);
		request->target.SendMessage(&lookedUp);
	}
	delete request;
	return 0;
}


struct GnudbRequest {
	ScanRequest	scan;
	Disc		disc;
};


static int32
GnudbThread(void* data)
{
	GnudbRequest* request = static_cast<GnudbRequest*>(data);
	std::vector<Album>* matches = new std::vector<Album>;
	status_t status = LookUpGnudb(request->disc, request->scan.gnudbEmail, *matches);
	SendMatches(request->scan, kMsgOtherMatches, SOURCE_GNUDB, status, matches);
	delete request;
	return 0;
}


struct CoverRequest {
	BMessenger	target;
	BString		releaseID;
};


static int32
CoverThread(void* data)
{
	CoverRequest* request = static_cast<CoverRequest*>(data);
	BString path;
	status_t status = FetchCover(request->releaseID, path);
	BMessage message(kMsgCoverReady);
	message.AddString("release", request->releaseID);
	message.AddString("path", status == B_OK ? path.String() : "");
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


struct CoverSearch {
	BMessenger	target;
	int32		generation;
	BString		key;
	BString		artist;
	BString		album;
	bool		iTunes;
	bool		deezer;
	bool		discogs;
};


static int32
CoverSearchThread(void* data)
{
	CoverSearch* request = static_cast<CoverSearch*>(data);
	CoverHits hits = FindCovers(request->artist, request->album, request->iTunes,
		request->deezer, request->discogs);
	BMessage message(kMsgCoverCandidates);
	message.AddInt32("generation", request->generation);
	message.AddString("key", request->key);
	const std::vector<CoverHit>* lists[] = { &hits.itunes, &hits.deezer, &hits.discogs };
	for (int32 group = 0; group < 3; group++) {
		for (const CoverHit& hit : *lists[group]) {
			message.AddString("url", hit.url);
			message.AddString("label", hit.label);
			message.AddInt32("group", group + 1);
		}
	}
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


struct CreditsRequest {
	BMessenger	target;
	BString		releaseID;
	int32		disc;
	size_t		tracks;
	bool		hiddenTrack;
};


static int32
CreditsThread(void* data)
{
	CreditsRequest* request = static_cast<CreditsRequest*>(data);
	std::vector<Track> tracks(request->tracks);
	for (size_t i = 0; i < tracks.size(); i++)
		tracks[i].number = request->hiddenTrack ? i : i + 1;
	status_t status = FetchCredits(request->releaseID, request->disc, tracks);

	BMessage message(kMsgCredits);
	message.AddString("release", request->releaseID);
	message.AddInt32("status", status);
	for (const Track& track : tracks) {
		message.AddString("composer", track.composer);
		message.AddString("isrc", track.isrc);
	}
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


struct EjectRequest {
	Disc		disc;
	BMessenger	target;
};


static int32
EjectThread(void* data)
{
	EjectRequest* request = static_cast<EjectRequest*>(data);
	BMessage message(kMsgEjected);
	message.AddInt32("status", EjectDisc(request->disc));
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


// even a command that answers at once can wait on a busy drive
static int32
SpinUpThread(void* data)
{
	BString* device = static_cast<BString*>(data);
	StartDriveMotor(device->String());
	delete device;
	return 0;
}


struct RipRequest {
	RipJob				job;
	BMessenger			target;
	std::atomic<bool>*	cancel;
	bool				claimed = true;	// a retry never touches the drive
};


static int32
RipThread(void* data)
{
	RipRequest* request = static_cast<RipRequest*>(data);
	RunRipJob(request->job, request->target, *request->cancel);
	if (request->claimed)
		ReleaseDrive();
	delete request;
	return 0;
}


static void
StartThread(thread_func function, const char* name, void* data)
{
	resume_thread(spawn_thread(function, name, B_NORMAL_PRIORITY, data));
}


static BButton*
ArrowButton(const char* name, const char* label, uint32 what)
{
	BButton* button = new BButton(name, label, new BMessage(what));
	float width = be_plain_font->Size() * 2.5f;
	button->SetExplicitSize(BSize(width, B_SIZE_UNSET));
	return button;
}


static BTextControl*
Field(const char* name, const char* label, uint32 what)
{
	BTextControl* control = new BTextControl(name, label, "", NULL);
	control->SetModificationMessage(new BMessage(what));
	return control;
}


// Edits one track's own details. It stays open beside the main window while you
// step through the tracks. The fields belong to the main window, which handles
// their edits.
class TrackWindow : public BWindow {
public:
	TrackWindow(const BMessenger& owner, BTextControl* title, BTextControl* artist,
		BTextControl* composer, BStringView* outputLabel, BStringView* output,
		BStringView* info)
		:
		BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Track"), B_TITLED_WINDOW,
			B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_ASYNCHRONOUS_CONTROLS),
		fDismissed(false)
	{
		BButton* previous = new BButton("previous", B_TRANSLATE("◀ Previous"),
			new BMessage(kMsgTrackPrevious));
		BButton* next = new BButton("next", B_TRANSLATE("Next ▶"),
			new BMessage(kMsgTrackNext));
		previous->SetTarget(owner);
		next->SetTarget(owner);
		title->TextView()->SetExplicitMinSize(BSize(be_plain_font->Size() * 36, B_SIZE_UNSET));
		BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_SPACING)
			.Add(info)
			.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
				.AddTextControl(title, 0, 0, B_ALIGN_RIGHT)
				.AddTextControl(artist, 0, 1, B_ALIGN_RIGHT)
				.AddTextControl(composer, 0, 2, B_ALIGN_RIGHT)
				.Add(outputLabel, 0, 3)
				.Add(output, 1, 3)
			.End()
			.AddGroup(B_HORIZONTAL)
				.Add(previous)
				.Add(next)
				.AddGlue()
			.End();
		AddShortcut('[', B_COMMAND_KEY, new BMessage(kMsgTrackPrevious));
		AddShortcut(']', B_COMMAND_KEY, new BMessage(kMsgTrackNext));
		AddShortcut('W', B_COMMAND_KEY, new BMessage(B_QUIT_REQUESTED));
		fOwner = owner;
		// start its thread without showing it; the fields are then safe to lock
		Hide();
		Show();
	}

	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == kMsgTrackPrevious || message->what == kMsgTrackNext)
			fOwner.SendMessage(message->what);
		else
			BWindow::MessageReceived(message);
	}

	// closing only hides it, so the fields stay
	virtual bool QuitRequested()
	{
		if (fDismissed)
			return true;
		Hide();
		return false;
	}

	void Dismiss()
	{
		fDismissed = true;
		if (Lock())
			Quit();
	}

private:
	BMessenger	fOwner;
	bool		fDismissed;
};


// long strings must not widen the window
static BStringView*
Label(const char* name, uint32 truncation)
{
	BStringView* view = new BStringView(name, "");
	view->SetTruncation(truncation);
	view->SetExplicitMinSize(BSize(10, B_SIZE_UNSET));
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	return view;
}


MainWindow::MainWindow()
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE_SYSTEM_NAME("CD Masher"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE),
	fMatch(-1),
	fTrackWindow(NULL),
	fEdited(false),
	fScanGeneration(0),
	fCover(-1),
	fCoverPinned(false),
	fCoverLoading(false),
	fRipThread(-1),
	fCancel(false),
	fClock(NULL),
	fRipDone(false),
	fRipStarted(0),
	fRipTime(0),
	fReadSpeed(0),
	fEncodeSpeed(0),
	fEncodeFormat(-1),
	fReadingNow(0),
	fLatestEncode(0),
	fLatestFormat(-1),
	fActiveEncoders(0),
	fFolderPanel(NULL),
	fLayoutPanel(NULL)
{
	bigtime_t traced = system_time();
	auto trace = [&](const char* step) {
		if (getenv("CDMASHER_TRACE") == NULL)
			return;
		FILE* f = fopen("/tmp/cdm-trace.txt", "a");
		if (f != NULL) {
			fprintf(f, "startup: %s took %d ms\n", step, (int)((system_time() - traced) / 1000));
			fclose(f);
		}
		traced = system_time();
	};
	fSettings.Load();
	trace("settings");
	PruneRipLogs();
	trace("prune logs");
	_BuildLayout();
	trace("layout");
	_UpdateFolders();
	trace("folders");

	float em = be_plain_font->Size();
	if (fSettings.frame.IsValid()) {
		MoveTo(fSettings.frame.LeftTop());
		ResizeTo(fSettings.frame.Width(), fSettings.frame.Height());
	} else {
		ResizeTo(em * 68, em * 72);
		CenterOnScreen();
	}
	MoveOnScreen();

	// without this the layout caps the width and the window can't be widened
	GetLayout()->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	SetDiscogsToken(fSettings.discogsToken);
	_BuildPreferences(!fSettings.setupShown);
	trace("window");
	fVolumes.StartWatching(this);
	trace("watching");
	_Scan();
	trace("scan start");
}


MainWindow::~MainWindow()
{
	delete fFolderPanel;
	delete fLayoutPanel;
	delete fClock;
}


void
MainWindow::Show()
{
	BWindow::Show();
	// the checklist introduces itself once; afterwards it's in the App menu
	if (!fSettings.setupShown) {
		fSettings.setupShown = true;
		PostMessage(kMsgFirstRun);
	}
	// a little after start, so it never competes with reading the disc
	BMessage check(kMsgUpdateCheck);
	BMessageRunner::StartSending(BMessenger(this), &check, 20000000, 1);
}


void
MainWindow::_BuildLayout()
{
	BMenuBar* menuBar = new BMenuBar("menu");
	BLayoutBuilder::Menu<>(menuBar)
		.AddMenu(B_TRANSLATE("App"))
			.AddItem(B_TRANSLATE("About CD Masher"), B_ABOUT_REQUESTED)
			.AddItem(B_TRANSLATE("User Guide"), kMsgUserGuide)
			.AddItem(B_TRANSLATE("Check for updates" B_UTF8_ELLIPSIS), kMsgUpdateNow)
			.AddItem(B_TRANSLATE("Preferences" B_UTF8_ELLIPSIS), kMsgPreferences, ',')
			.AddItem(B_TRANSLATE("Setup assistant" B_UTF8_ELLIPSIS), kMsgSetup)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Show in Deskbar"), kMsgDeskbar)
			.AddItem(B_TRANSLATE("Desktop replicant" B_UTF8_ELLIPSIS), kMsgDesktop)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Quit"), B_QUIT_REQUESTED, 'Q')
		.End()
		.AddMenu(B_TRANSLATE("Disc"))
			.AddItem(B_TRANSLATE("Look up Album again"), kMsgScan, 'R')
			.AddItem(B_TRANSLATE("Eject disc"), kMsgEjectDisc, 'E')
			.AddSeparator()
			.AddItem(B_TRANSLATE("Retry failed encodes"), kMsgRetryEncodes)
		.End();

	BLayoutBuilder::Menu<>(menuBar)
		.AddMenu(B_TRANSLATE("Library"))
			.AddItem(B_TRANSLATE("Indexes and attributes" B_UTF8_ELLIPSIS), kMsgLibrary)
			.AddItem(B_TRANSLATE("Apply music column layout" B_UTF8_ELLIPSIS),
				kMsgApplyLayout)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Open Pantry"), kMsgOpenPantry)
		.End();

	_BuildQueriesMenu(menuBar);

	fArtist = Field("album artist", B_TRANSLATE("Album artist:"), kMsgEdited);
	fTitle = Field("album", B_TRANSLATE("Album:"), kMsgEdited);
	fYear = Field("year", B_TRANSLATE("Year:"), kMsgEdited);
	fReleased = Field("released", B_TRANSLATE("This release:"), kMsgEdited);
	fGenre = Field("genre", B_TRANSLATE("Genre:"), kMsgEdited);
	fDiscNumber = Field("disc", NULL, kMsgEdited);
	fDiscCount = Field("disc count", NULL, kMsgEdited);
	// the text fields stay small, and the label is right-aligned like the ones above it
	BStringView* discLabel = new BStringView("disc label", B_TRANSLATE("Disc:"));
	BStringView* ofLabel = new BStringView("of label", B_TRANSLATE("of:"));
	discLabel->SetExplicitAlignment(BAlignment(B_ALIGN_RIGHT, B_ALIGN_MIDDLE));
	for (BTextControl* disc : { fDiscNumber, fDiscCount }) {
		disc->SetExplicitMinSize(BSize(be_plain_font->Size() * 4, B_SIZE_UNSET));
		disc->SetExplicitMaxSize(BSize(be_plain_font->Size() * 4, B_SIZE_UNSET));
	}
	fTitle->TextView()->SetExplicitMinSize(BSize(be_plain_font->Size() * 32, B_SIZE_UNSET));
	// labelled like the fields above it
	fCompilation = new BCheckBox("compilation", B_TRANSLATE("Compilation"),
		new BMessage(kMsgEdited));
	BPopUpMenu* sources = new BPopUpMenu("source");
	// filled by _UpdateSources(), which leaves out what the preferences turn off
	fSourceMenu = new BMenuField("source", B_TRANSLATE("Source:"), sources);
	_UpdateSources();
	fSourceMenu->MenuBar()->SetExplicitMinSize(BSize(be_plain_font->Size() * 13,
		B_SIZE_UNSET));
	fSourceMenu->MenuBar()->SetExplicitMaxSize(BSize(be_plain_font->Size() * 17,
		B_SIZE_UNSET));
	fMatchLabel = Label("match", B_TRUNCATE_END);
	fEjectButton = new BButton("eject disc", B_TRANSLATE("⏏ Eject"),
		new BMessage(kMsgEjectDisc));
	fEjectButton->SetToolTip(B_TRANSLATE("Eject the disc"));
	fPreviousMatch = ArrowButton("previous match", "◀", kMsgPreviousMatch);
	fNextMatch = ArrowButton("next match", "▶", kMsgNextMatch);
	// as tall as the details they step through
	for (BButton* arrow : { fPreviousMatch, fNextMatch })
		arrow->SetExplicitMaxSize(BSize(arrow->ExplicitMaxSize().width, B_SIZE_UNLIMITED));

	fCoverView = new CoverView();
	fCoverView->SetToolTip(B_TRANSLATE("Click to view the cover at full size, or drop an "
		"image file here to use it"));
	fCoverInfo = Label("cover info", B_TRUNCATE_END);
	fCoverInfo->SetAlignment(B_ALIGN_CENTER);
	fCoverInfo->SetExplicitMinSize(BSize(be_plain_font->Size() * 10, B_SIZE_UNSET));

	float em = be_plain_font->Size();
	fTracks = new BColumnListView("tracks", B_NAVIGABLE, B_FANCY_BORDER);
	fTracks->AddColumn(new CheckColumn(B_TRANSLATE("Rip"), em * 3), kColumnRip);
	fTracks->AddColumn(new BStringColumn("#", em * 3, em * 3, em * 5, B_TRUNCATE_END,
		B_ALIGN_RIGHT), kColumnNumber);
	fTracks->AddColumn(new BStringColumn(B_TRANSLATE("Title"), em * 19, em * 8, em * 80,
		B_TRUNCATE_END), kColumnTitle);
	fTracks->AddColumn(new BStringColumn(B_TRANSLATE("Artist"), em * 11, em * 8, em * 60,
		B_TRUNCATE_END), kColumnArtist);
	fTracks->AddColumn(new BStringColumn(B_TRANSLATE("Composer"), em * 12, em * 6, em * 60,
		B_TRUNCATE_END), kColumnComposer);
	fTracks->AddColumn(new BStringColumn(B_TRANSLATE("Length"), em * 5, em * 4, em * 8,
		B_TRUNCATE_END, B_ALIGN_RIGHT), kColumnLength);
	BStringColumn* statusColumn = new BStringColumn(B_TRANSLATE("Status"), em * 15, em * 12,
		em * 24, B_TRUNCATE_END);
	fTracks->AddColumn(statusColumn, kColumnStatus);
	BStringColumn* isrc = new BStringColumn("ISRC", em * 10, em * 6, em * 14, B_TRUNCATE_END);
	fTracks->AddColumn(isrc, kColumnISRC);
	// right-clicking a column title shows or hides columns
	fTracks->SetColumnVisible(isrc, false);
	if (!fSettings.columns.IsEmpty())
		fTracks->LoadState(&fSettings.columns);
	// a width saved before the statuses grew would cut them off
	if (statusColumn->Width() < em * 15)
		statusColumn->SetWidth(em * 15);
	fTracks->SetSortingEnabled(false);
	fTracks->SetSelectionMode(B_SINGLE_SELECTION_LIST);
	fTracks->SetSelectionMessage(new BMessage(kMsgTrackSelected));
	fTracks->SetInvocationMessage(new BMessage(kMsgOpenTrack));
	fTracks->SetExplicitMinSize(BSize(em * 40, em * 7));

	fTrackTitle = Field("track title", B_TRANSLATE("Track title:"), kMsgTrackEdited);
	fTrackArtist = Field("track artist", B_TRANSLATE("Track artist:"), kMsgTrackEdited);
	fTrackComposer = Field("track composer", B_TRANSLATE("Composer:"), kMsgTrackEdited);
	fQuality = new BMenuField("quality", NULL, new BPopUpMenu("quality"));
	fQuality->SetToolTip(B_TRANSLATE("Quality"));
	// each menu keeps the width of its widest choice, whichever format is shown
	{
		float em = be_plain_font->Size();
		float lossless = be_plain_font->StringWidth(B_TRANSLATE("Apple Lossless (ALAC)"))
			+ em * 3;
		float lossy = be_plain_font->StringWidth("Ogg Vorbis") + em * 3;
		fFormatWidths[0] = lossy;
		fFormatWidths[1] = lossless;
	}

	static const char* kRowNames[kRows] = { "lossy", "lossless" };
	static const char* kRowTitles[kRows] = { B_TRANSLATE_MARK("Save lossy files"),
		B_TRANSLATE_MARK("Save lossless files") };
	for (int32 row = 0; row < kRows; row++) {
		BString name(kRowNames[row]);
		BPopUpMenu* menu = new BPopUpMenu(name);
		auto add = [&](Format format) {
			BMessage* message = new BMessage(kMsgFormat);
			message->AddInt32("format", format);
			BMenuItem* item = new BMenuItem(format == FORMAT_ALAC
				? B_TRANSLATE("Apple Lossless (ALAC)") : FormatName(format), message);
			menu->AddItem(item);
			item->SetMarked(format == _RowFormat(row));
		};
		if (row == 0) {
			for (Format format : kLossyFormats)
				add(format);
		} else {
			for (Format format : kLosslessFormats)
				add(format);
		}
		fFormat[row] = new BMenuField(name << " format", NULL, menu);
		fFormat[row]->MenuBar()->SetExplicitMinSize(BSize(fFormatWidths[row], B_SIZE_UNSET));
		fFormat[row]->MenuBar()->SetExplicitMaxSize(BSize(fFormatWidths[row], B_SIZE_UNSET));

		// the group's title is its checkbox
		fEnabled[row] = new BCheckBox(kRowNames[row],
			B_TRANSLATE_NOCOLLECT(kRowTitles[row]), new BMessage(kMsgOutputChanged));
		fEnabled[row]->SetFont(be_bold_font);
		fEnabled[row]->SetValue(fSettings.formats[_RowFormat(row)].enabled);
	}

	fImage = new BCheckBox("image", B_TRANSLATE("Save whole-disc image"),
		new BMessage(kMsgOutputChanged));
	fImage->SetFont(be_bold_font);
	fImage->SetValue(fSettings.formats[FORMAT_IMAGE].enabled);
	fImage->SetToolTip(B_TRANSLATE("Also saves the whole disc as one FLAC file with a .cue "
		"sheet, in the image folder set in Preferences.\nEvery track is read for it, "
		"whichever are chosen."));

	// the format menus line up, with MP3's options under them
	auto leftAligned = [](std::initializer_list<BView*> views) {
		BGroupView* group = new BGroupView(B_HORIZONTAL, B_USE_SMALL_SPACING);
		for (BView* view : views)
			group->GroupLayout()->AddView(view, 0);
		group->GroupLayout()->AddItem(BSpaceLayoutItem::CreateGlue(), 1);
		return group;
	};
	BStringView* imageNote = new BStringView("image note",
		B_TRANSLATE("A FLAC file and CUE sheet of the entire disc."));
	imageNote->SetHighUIColor(B_PANEL_TEXT_COLOR, B_DISABLED_LABEL_TINT);
	_FillQualities();
	// the longest quality label sizes the menu, which then stays put
	fQuality->MenuBar()->SetExplicitMinSize(BSize(
		fQuality->MenuBar()->StringWidth(kMP3Qualities[3].label)
			+ be_plain_font->Size() * 3, B_SIZE_UNSET));

	fPreview = Label("preview", B_TRUNCATE_MIDDLE);
	// however long the path, it mustn't widen the columns above it
	fPreview->SetExplicitPreferredSize(BSize(10, B_SIZE_UNSET));
	fOutputLabel = new BStringView("output label", B_TRANSLATE("Output filename:"));
	fOutputLabel->SetExplicitAlignment(BAlignment(B_ALIGN_RIGHT, B_ALIGN_MIDDLE));
	fTrackInfo = Label("track info", B_TRUNCATE_END);

	fAnimation = new RipAnimation();
	BGridLayout* rows = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING);
	BView* formats = new BView("formats", 0);
	formats->SetLayout(rows);
	// each group's checkbox is its title
	rows->AddView(fEnabled[1], 0, 0);
	rows->AddView(leftAligned({ fFormat[1] }), 1, 0, 2);
	rows->AddView(fEnabled[0], 0, 1);
	rows->AddView(leftAligned({ fFormat[0], fQuality }), 1, 1, 2);
	BGroupView* imageRow = leftAligned({ fImage, imageNote });
	rows->AddView(imageRow, 0, 2, 3);
	// as tall as everything beside it, to sit in the middle of that space
	rows->AddView(fAnimation, 3, 0, 1, 3);
	rows->SetColumnWeight(3, 10);
	rows->SetHorizontalSpacing(B_USE_SMALL_SPACING);

	fProgress = new BStatusBar("progress");
	fProgress->SetMaxValue(1);
	fProgress->SetBarHeight(em);
	fStatus = Label("status", B_TRUNCATE_END);
	fStats = Label("stats", B_TRUNCATE_END);
	fEject = new BCheckBox("eject", B_TRANSLATE("Eject disc when done"),
		new BMessage(kMsgOutputChanged));
	fEject->SetValue(fSettings.ejectWhenDone);
	fCareful = new BCheckBox("careful", B_TRANSLATE("Careful reading"),
		new BMessage(kMsgOutputChanged));
	fCareful->SetValue(fSettings.carefulRead);
	fAutoRip = new BCheckBox("auto rip", B_TRANSLATE("Rip when inserted"),
		new BMessage(kMsgOutputChanged));
	fAutoRip->SetValue(fSettings.ripWhenInserted);
	BString autoTip;
	autoTip.SetToFormat(B_TRANSLATE("Rips a newly inserted disc %d seconds after it's "
		"looked up.\nA click or key press pauses it."), (int)kAutoRipSeconds);
	fAutoRip->SetToolTip(autoTip.String());
	fCareful->SetToolTip(B_TRANSLATE("Reads through paranoia, compares each track with a "
		"separate read and flags what it can't vouch for.\nMuch slower. It can't catch a "
		"drive that returns the same wrong audio every time."));
	fRip = new BButton("rip", B_TRANSLATE("Rip"), new BMessage(kMsgRip));
	fStop = new BButton("stop", B_TRANSLATE("Stop"), new BMessage(kMsgStop));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(menuBar)
		// kept close, so the window fits a screen 768 pixels tall
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_SPACING)
			.AddGroup(B_HORIZONTAL)
				.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
					// the match line has the whole width over the arrows and fields
					.AddGroup(B_HORIZONTAL)
						.Add(fMatchLabel, 10)
						.Add(fSourceMenu, 0)
					.End()
					.AddGroup(B_HORIZONTAL)
						.Add(fPreviousMatch)
						.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
							.AddTextControl(fArtist, 0, 0, B_ALIGN_RIGHT, 1, 3)
							.AddTextControl(fTitle, 0, 1, B_ALIGN_RIGHT, 1, 3)
							.AddTextControl(fYear, 0, 2, B_ALIGN_RIGHT)
							.AddTextControl(fReleased, 2, 2, B_ALIGN_RIGHT)
							.AddTextControl(fGenre, 0, 3, B_ALIGN_RIGHT, 1, 3)
							.Add(discLabel, 0, 4)
							.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING, 1, 4, 3)
								.Add(fDiscNumber)
								.Add(ofLabel)
								.Add(fDiscCount)
								.AddGlue()
								.Add(fCompilation)
							.End()
							.SetColumnWeight(1, 10)
						.End()
						.Add(fNextMatch)
					.End()
					.AddGlue()
				.End()
				.AddStrut(B_USE_DEFAULT_SPACING)
				.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING)
					.Add(fCoverInfo)
					.Add(fCoverView)
				.End()
			.End()
			.Add(fTracks, 10)
			.Add(formats)
			.Add(fProgress)
			.AddGroup(B_HORIZONTAL)
				.Add(fStatus, 10)
				.Add(fAutoRip)
				.Add(fCareful)
				.Add(fEject)
			.End()
			// the speed line takes the room between the buttons
			.AddGroup(B_HORIZONTAL)
				.Add(fEjectButton)
				.Add(fStats, 10)
				.Add(fStop)
				.Add(fRip)
			.End()
		.End();

	SetDefaultButton(fRip);
	fTrackWindow = new TrackWindow(BMessenger(this), fTrackTitle, fTrackArtist,
		fTrackComposer, fOutputLabel, fPreview, fTrackInfo);
	for (BTextControl* control : { fTrackTitle, fTrackArtist, fTrackComposer })
		control->SetTarget(this);
	// as wide as Rip at its widest, with Eject to match at the other end
	float width = 0;
	for (const char* label : { B_TRANSLATE("Rip again"), B_TRANSLATE("Ripping" B_UTF8_ELLIPSIS),
			B_TRANSLATE("⏏ Eject") }) {
		width = std::max(width, fRip->StringWidth(label) + be_plain_font->Size() * 3);
	}
	for (BButton* button : { fRip, fEjectButton })
		button->SetExplicitSize(BSize(width, B_SIZE_UNSET));
}


void
MainWindow::MessageReceived(BMessage* message)
{
	// CDMASHER_TRACE=1 notes every message that kept the window busy for over 40 ms
	struct Timer {
		Timer(uint32 what) : what(what), start(system_time()) {}
		~Timer()
		{
			const bigtime_t took = system_time() - start;
			if (took > 40000 && getenv("CDMASHER_TRACE") != NULL) {
				FILE* f = fopen("/tmp/cdm-trace.txt", "a");
				if (f != NULL) {
					fprintf(f, "%c%c%c%c (%08x) took %d ms\n", (char)(what >> 24),
						(char)(what >> 16), (char)(what >> 8), (char)what, (unsigned)what,
						(int)(took / 1000));
					fclose(f);
				}
			}
		}
		uint32 what;
		bigtime_t start;
	} timer(message->what);
	if (message->WasDropped() && message->HasRef("refs")) {
		_HandleDrop(message);
		return;
	}

	switch (message->what) {
		case B_NODE_MONITOR:
		{
			int32 opcode = message->GetInt32("opcode", 0);
			if ((opcode == B_DEVICE_MOUNTED || opcode == B_DEVICE_UNMOUNTED)
				&& fRipThread < 0) {
				fDiscInserted = fDiscInserted || opcode == B_DEVICE_MOUNTED;
				// give Haiku a moment to name the tracks
				BMessage scan(kMsgScan);
				BMessageRunner::StartSending(this, &scan, 3000000, 1);
			}
			break;
		}

		case kMsgScan:
			if (fRipThread < 0)
				_Scan();
			break;

		case kMsgDiscFound:
		{
			Disc* disc = NULL;
			if (message->FindPointer("disc", (void**)&disc) != B_OK)
				break;
			if (message->GetInt32("generation", 0) == fScanGeneration) {
				if (message->GetInt32("status", B_ERROR) != B_OK) {
					_ClearDisc(B_TRANSLATE("Insert an audio CD."));
				} else {
					if (!fEjectedOutcome.IsEmpty()) {
						// a new disc starts afresh
						fEjectedOutcome = "";
						fProgress->SetTo(0);
						_ForgetDone();
					}
					// a disc that has just arrived, not one looked at again
					if (fDiscInserted && disc->id != fDisc.id) {
						_PauseAutoRip();
						fAutoGeneration = fSettings.ripWhenInserted ? fScanGeneration : 0;
						fPreferredAnswered = false;
					}
					fDiscInserted = false;
					// stats belong to the disc they were measured on
					if (disc->id != fDisc.id) {
						fAnimation->Reset();
						fRipStarted = 0;
						_ShowStats();
					}
					fDisc = *disc;
					fDriveName = fDisc.driveName;
					_SendPreferences();
					// a drive that's already turning reads without stalling early on
					_SpinUp();
					for (std::vector<Album>& source : fSources)
						source.clear();
					fSources[SOURCE_DISC].assign(1, fDisc.info);
					fSource = SOURCE_DISC;
					fSourcePicked = false;
					fMatches = fSources[SOURCE_DISC];
					fStatuses.assign(fDisc.info.tracks.size(), "");
					fCreditsRequested.clear();
					fCreditsPending.clear();
					fCoverPinned = false;
					fCovers.clear();
					_ShowMatch(0);
					fStatus->SetText(B_TRANSLATE("Looking up the disc" B_UTF8_ELLIPSIS));
				}
			}
			delete disc;
			break;
		}

		case kMsgReleases:
		case kMsgOtherMatches:
			_SourceArrived(message);
			break;

		case kMsgCoverReady:
		{
			if (fCoverID == message->GetString("release", "")) {
				fCoverPath = message->GetString("path", "");
				fCoverLoading = false;
				_ShowCover(fCoverPath);
				_UpdateControls();
			}
			break;
		}

		case kMsgOpenPantry:
			// Pantry manages the library; without it, its web page explains
			if (be_roster->Launch("application/x-vnd.OJDorson-Pantry") != B_OK)
			{
				char* url = (char*)"https://github.com/ojdorson/pantry";
				be_roster->Launch("application/x-vnd.Be.URL.https", 1, &url);
			}
			break;

		case kMsgLibrary:
		case kMsgPrefsIndexes:
			_ShowLibrary();
			break;

		case kMsgLibrarySkipped:
			fSettings.skippedDrives.MakeEmpty();
			message->FindStrings("skip", &fSettings.skippedDrives);
			_SaveSettings();
			break;

		case kMsgUpdateCheck:
			if (fSettings.checkUpdates && time(NULL) - fSettings.lastUpdateCheck > 24 * 3600)
				_StartUpdateCheck(false);
			break;

		case kMsgUpdateNow:
			_StartUpdateCheck(true);
			break;

		case kMsgUpdateResult:
			_UpdateChecked(message);
			break;

		case kMsgUserGuide:
			if (!fGuideWindow.IsValid()) {
				UserGuideWindow* window = new UserGuideWindow();
				fGuideWindow = BMessenger(window);
				window->Show();
			}
			fGuideWindow.SendMessage(kMsgGuideShow);
			break;

		case kMsgPreferences:
			_ShowPreferences();
			break;

		case kMsgDeskbar:
			TrayDeskbarToggle();
			break;

		case kMsgDesktop:
			TrayPutOnDesktop();
			break;

		case kMsgTrayAction:
		{
			const BString action = message->GetString("action", "");
			if (action == "rip" && fRipThread < 0)
				PostMessage(kMsgRip);
			else if (action == "eject")
				_Eject();
			break;
		}

		case kMsgFirstRun:
		case kMsgSetup:
		{
			if (fSetupWindow.IsValid())
				fSetupWindow.SendMessage(B_QUIT_REQUESTED);
			SetupWindow* window = new SetupWindow(BMessenger(this));
			fSetupWindow = BMessenger(window);
			window->Show();
			break;
		}

		case kMsgSetupPrefs:
		{
			_ShowPreferences();
			BMessage show(kMsgPrefsShow);
			show.AddInt32("tab", message->GetInt32("tab", 0));
			fPreferencesWindow.SendMessage(&show);
			break;
		}

		case kMsgPrefsBuilt:
			message->FindMessenger("window", &fPreferencesWindow);
			fPreferencesBuilding = false;
			if (fPreferencesWanted) {
				fPreferencesWanted = false;
				_ShowPreferences();
			}
			break;

		case kMsgPrefsChooseModel:
			_ChooseLayoutFolder(kMsgModelChosen, B_TRANSLATE("Copy layout"));
			break;

		case kMsgPrefsApplyNew:
			fSettings.applyLayout = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgApplyLayout:
			if (fSettings.layout.IsEmpty()) {
				BAlert* alert = new BAlert("layout", B_TRANSLATE("First copy the layout of a "
					"folder you've arranged, in Preferences."), B_TRANSLATE("Cancel"),
					B_TRANSLATE("Open Preferences"));
				alert->SetShortcut(0, B_ESCAPE);
				if (alert->Go() == 1)
					_ShowPreferences();
			} else
				_ChooseLayoutFolder(kMsgTargetChosen, B_TRANSLATE("Apply here"));
			break;

		case kMsgModelChosen:
		case kMsgTargetChosen:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) != B_OK)
				break;
			if (message->what == kMsgModelChosen)
				_CopyLayout(ref);
			else
				_ApplyLayoutBelow(ref);
			break;
		}

		case kMsgPrefsChooseFolder:
			if (fRipThread < 0) {
				fRipAfterFolder = false;
				_ChooseFolder(message->GetInt32("format", 0));
			}
			break;

		case kMsgCoverCandidates:
			if (message->GetInt32("generation", 0) == fScanGeneration) {
				fCoverCache[message->GetString("key", "")] = *message;
				_ApplyCoverHits(message);
			}
			break;

		case kMsgCredits:
			_CreditsLoaded(message);
			break;

		case kMsgSource:
		{
			int32 source = message->GetInt32("source", SOURCE_DISC);
			if (fRipThread >= 0 || source == fSource || fSources[source].empty()) {
				_UpdateSources();
				break;
			}
			if (fEdited) {
				BAlert* alert = new BAlert("edits",
					B_TRANSLATE("Showing another source discards your edits."),
					B_TRANSLATE("Cancel"), B_TRANSLATE("Discard edits"));
				alert->SetShortcut(0, B_ESCAPE);
				if (alert->Go() == 0) {
					_UpdateSources();
					break;
				}
			}
			fSourcePicked = true;
			fCoverPinned = false;
			_ShowSource(source);
			break;
		}

		case kMsgPrefsLookup:
		{
			fSettings.preferredSource = message->GetInt32("preferred", SOURCE_MUSICBRAINZ);
			fSettings.useGnudb = message->GetBool("gnudb", false);
			fSettings.useMusicBrainz = message->GetBool("musicbrainz", true);
			fSettings.useCDText = message->GetBool("cdtext", true);
			fSettings.useHaiku = message->GetBool("haiku", true);
			fSettings.gnudbEmail = message->GetString("email", "");
			_SaveSettings();
			bool disc = !fAlbum.tracks.empty() && fRipThread < 0;
			if (disc && !fEdited && !fSourcePicked && _BestSource() != fSource)
				_ShowSource(_BestSource());
			else
				_UpdateSources();
			// only once the address is finished, never while it's being typed
			if (disc && message->GetBool("ask now", false) && fSettings.useGnudb
				&& ValidEmail(fSettings.gnudbEmail) && fSources[SOURCE_GNUDB].empty()) {
				fStatus->SetText(B_TRANSLATE("Asking gnudb" B_UTF8_ELLIPSIS));
				StartThread(GnudbThread, "gnudb lookup", new GnudbRequest{
					{ BMessenger(this), fScanGeneration, fSettings.gnudbEmail }, fDisc });
			}
			break;
		}

		case kMsgPreviousMatch:
			_SwitchMatch(-1);
			break;
		case kMsgNextMatch:
			_SwitchMatch(1);
			break;
		case kMsgPreviousCover:
			_StepCover(-1);
			break;
		case kMsgNextCover:
			_StepCover(1);
			break;

		case kMsgCoverClicked:
		{
			if (fCoverPath.IsEmpty())
				break;
			// one viewer at a time; closing it may change the cover
			if (fCoverWindow.IsValid()) {
				fCoverWindow.SendMessage(kMsgActivateViewer);
				break;
			}
			std::vector<BString> labels;
			for (const BString& id : fCovers)
				labels.push_back(fCoverLabels[id]);
			CoverWindow* window = new CoverWindow(BMessenger(this), fCovers, labels, fCoverID,
				fCoverPath);
			fCoverWindow = BMessenger(window);
			window->Show();
			break;
		}

		case kMsgCoverChosen:
		{
			BString release = message->GetString("release", "");
			if (fRipThread >= 0 || release == fCoverID)
				break;
			// the disc may have changed while the viewer was open
			for (const BString& cover : fCovers) {
				if (cover == release) {
					fCoverPinned = true;
					_SelectCover(release);
					break;
				}
			}
			break;
		}

		case kMsgCoverDropped:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) != B_OK || fRipThread >= 0)
				break;
			BPath path(&ref);
			BBitmap* bitmap = BTranslationUtils::GetBitmap(path.Path());
			if (bitmap != NULL) {
				fCoverID = "";
				fCoverPath = path.Path();
				fCoverPinned = true;
				fCoverLoading = false;
				_UpdateControls();
				delete bitmap;
				_ShowCover(fCoverPath);
			}
			break;
		}

		case kMsgEdited:
			// text controls also send this for text set by the program, and it
			// arrives late, so only a real difference counts as an edit
			if (_ReadFields()) {
				fEdited = true;
				_UpdatePreview();
			}
			break;

		case kMsgTrackSelected:
			_ShowTrack();
			_UpdatePreview();
			break;

		case kMsgTrackEdited:
		{
			BAutolock trackLock(fTrackWindow);
			int32 index = _SelectedTrack();
			if (index >= 0 && (fAlbum.tracks[index].title != fTrackTitle->Text()
					|| fAlbum.tracks[index].artist != fTrackArtist->Text()
					|| fAlbum.tracks[index].composer != fTrackComposer->Text())) {
				fAlbum.tracks[index].title = fTrackTitle->Text();
				fAlbum.tracks[index].artist = fTrackArtist->Text();
				fAlbum.tracks[index].composer = fTrackComposer->Text();
				fEdited = true;
				_UpdateRow(index);
				_UpdatePreview();
			}
			break;
		}

		case kMsgOpenTrack:
			_OpenTrackWindow();
			break;

		case kMsgTrackPrevious:
			_StepTrack(-1);
			break;

		case kMsgTrackNext:
			_StepTrack(1);
			break;

		case kMsgToggleTrack:
		{
			if (fRipThread < 0)
				_ForgetDone();
			int32 index = _SelectedTrack();
			if (index >= 0 && fRipThread < 0) {
				fAlbum.tracks[index].selected = !fAlbum.tracks[index].selected;
				_UpdateRow(index);
				_UpdateControls();
			}
			break;
		}

		case kMsgRipClicked:
		{
			_ForgetDone();
			void* row = NULL;
			if (message->FindPointer("row", &row) != B_OK || fRipThread >= 0)
				break;
			for (size_t i = 0; i < fRows.size(); i++) {
				if (fRows[i] == row) {
					fAlbum.tracks[i].selected = !fAlbum.tracks[i].selected;
					_UpdateRow(i);
					_UpdateControls();
					break;
				}
			}
			break;
		}

		case kMsgOutputChanged:
			fRipDone = false;
			_SaveSettings();
			_UpdatePreview();
			_UpdateControls();
			break;

		case kMsgFormat:
		{
			Format format = (Format)message->GetInt32("format", FORMAT_MP3);
			if (IsLossy(format)) {
				fSettings.lossyFormat = format;
				_FillQualities();
			} else
				fSettings.losslessFormat = format;
			_UpdateFolders();
			_SendPreferences();
			fRipDone = false;
			_SaveSettings();
			_UpdatePreview();
			_UpdateControls();
			break;
		}

		case kMsgFolderChosen:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK) {
				_SetFolder(message->GetInt32("format", 0), ref);
				if (fRipAfterFolder) {
					fRipAfterFolder = false;
					PostMessage(kMsgRip);
				}
			}
			break;
		}

		// the folder panel was closed
		case B_CANCEL:
			fRipAfterFolder = false;
			break;

		case kMsgRip:
			_PauseAutoRip();
			_StartRip();
			break;

		case kMsgLookupDone:
			if (fAutoGeneration != 0
				&& message->GetInt32("generation", 0) == fAutoGeneration) {
				fAutoGeneration = 0;
				_StartCountdown();
			}
			break;

		case kMsgCountdown:
			_CountDown();
			break;

		case kMsgEjectDisc:
			_Eject();
			break;

		case kMsgStop:
			fCancel = true;
			fStatus->SetText(B_TRANSLATE("Stopping" B_UTF8_ELLIPSIS));
			break;

		case kMsgRipProgress:
		{
			int32 index = message->GetInt32("track", -1);
			if (index >= 0 && index < (int32)fStatuses.size()) {
				fStatuses[index] = message->GetString("status", "");
				_UpdateRow(index);
				fProgress->SetTo(message->GetFloat("done", 0));
				fStatus->SetText(message->GetString("summary", ""));
				fReadSpeed = message->GetDouble("read speed", 0);
				fEncodeSpeed = message->GetDouble("encode speed", 0);
				fEncodeFormat = message->GetInt32("encode format", -1);
				fReadingNow = message->GetDouble("reading now", 0);
				fLatestEncode = message->GetDouble("latest encode", 0);
				fLatestFormat = message->GetInt32("latest format", -1);
				fActiveEncoders = message->GetInt32("active encoders", 0);
				BString stage = message->GetString("stage", "");
				if (!stage.IsEmpty()) {
					if (stage != fStage || index != fStageTrack)
						fStageStart = system_time();
					fStage = stage;
					fStageTrack = index;
				} else if (index == fStageTrack)
					fStage = "";
				_ShowStats();
				_AnimateRip(message);
			}
			break;
		}

		case kMsgDriveOffset:
		{
			BString drive = message->GetString("drive", "");
			fSettings.driveOffsets.RemoveName(drive);
			int32 offset;
			if (message->FindInt32("offset", &offset) == B_OK)
				fSettings.driveOffsets.AddInt32(drive, offset);
			fSettings.offsetSources.RemoveName(drive);
			BString source;
			if (message->FindString("source", &source) == B_OK)
				fSettings.offsetSources.AddString(drive, source);
			_SaveSettings();
			_SendPreferences();
			break;
		}

		case kMsgDriveOptions:
		{
			BString drive = message->GetString("drive", "");
			if (!drive.IsEmpty()) {
				fSettings.SetWarmUp(drive, message->GetBool("warm up", false));
			}
			bool careful = message->GetBool("careful", false);
			fCareful->SetValue(careful ? B_CONTROL_ON : B_CONTROL_OFF);
			fCarefulForNow = false;
			fSettings.carefulRead = careful;
			_SaveSettings();
			break;
		}

		case kMsgQuery:
		{
			BString predicate = message->GetString("predicate", "");
			int32 days = message->GetInt32("days", 0);
			if (days > 0) {
				// a time is a number to BFS, so the cut-off is worked out now
				predicate.SetToFormat("Rip:Date>%" B_PRId64,
					(int64)(time(NULL) - (time_t)days * 86400));
			}
			if (predicate.IsEmpty())
				break;
			if (!AnyDriveIndexes(predicate)) {
				// otherwise Tracker opens an empty window with no hint why
				BAlert* alert = new BAlert("no index", B_TRANSLATE("This search needs the "
					"indexes for how files were ripped, and no drive has them yet."),
					B_TRANSLATE("Cancel"), B_TRANSLATE("Indexes and attributes"
					B_UTF8_ELLIPSIS), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
				alert->SetShortcut(0, B_ESCAPE);
				if (alert->Go() == 1)
					_ShowLibrary();
				break;
			}
			entry_ref ref;
			if (WriteQueryFile(message->GetString("label", "Query"), predicate, ref) == B_OK)
				OpenInTracker(ref);
			break;
		}

		case kMsgShowLogs:
		{
			BString folder = RipLogFolder();
			create_directory(folder.String(), 0755);
			entry_ref ref;
			if (get_ref_for_path(folder.String(), &ref) == B_OK) {
				BMessage open(B_REFS_RECEIVED);
				open.AddRef("refs", &ref);
				BMessenger("application/x-vnd.Be-TRAK").SendMessage(&open);
			}
			break;
		}

		case kMsgPrefsNames:
			fSettings.names.album = message->GetString("album pattern",
				fSettings.names.album.String());
			fSettings.names.compilation = message->GetString("compilation pattern",
				fSettings.names.compilation.String());
			_SaveSettings();
			_UpdatePreview();
			break;

		case kMsgPrefsClear:
			for (FormatSettings& format : fSettings.formats) {
				format.folder = "";
				format.volume = "";
			}
			fSettings.layout.MakeEmpty();
			fSettings.layoutSource = "";
			fSettings.applyLayout = false;
			_UpdateFolders();
			_SaveSettings();
			_UpdatePreview();
			break;

		case kMsgPrefsSet:
		{
			bool value;
			if (message->FindBool("careful", &value) == B_OK) {
				fCareful->SetValue(value);
				fCarefulForNow = false;
			}
			if (message->FindBool("eject", &value) == B_OK)
				fEject->SetValue(value);
			if (message->FindBool("autorip", &value) == B_OK)
				fAutoRip->SetValue(value);
			if (message->FindBool("image", &value) == B_OK)
				fImage->SetValue(value);
			if (message->FindBool("id3v1", &value) == B_OK)
				fSettings.id3v1 = value;
			if (message->FindBool("extra tags", &value) == B_OK)
				fSettings.extraTags = value;
			if (message->FindBool("both names", &value) == B_OK)
				fSettings.bothNames = value;
			if (message->FindBool("cue sheet", &value) == B_OK)
				fSettings.cueSheet = value;
			if (message->FindBool("album log", &value) == B_OK)
				fSettings.albumLog = value;
			if (message->FindBool("accuraterip", &value) == B_OK)
				fSettings.checkAccurateRip = value;
			if (message->FindBool("ctdb", &value) == B_OK)
				fSettings.checkCTDB = value;
			if (message->FindBool("ctdb repair", &value) == B_OK)
				fSettings.repairCTDB = value;
			if (message->FindBool("save cover", &value) == B_OK)
				fSettings.saveCover = value;
			if (message->FindBool("lossy on", &value) == B_OK)
				fEnabled[0]->SetValue(value);
			if (message->FindBool("lossless on", &value) == B_OK)
				fEnabled[1]->SetValue(value);
			int32 edge;
			for (const char* key : { "lossy format", "lossless format" }) {
				if (message->FindInt32(key, &edge) != B_OK)
					continue;
				BMessage choose(kMsgFormat);
				choose.AddInt32("format", edge);
				PostMessage(&choose);
				BMenu* menu = fFormat[strcmp(key, "lossy format") == 0 ? 0 : 1]->Menu();
				for (int32 i = 0; i < menu->CountItems(); i++) {
					int32 format = -1;
					menu->ItemAt(i)->Message()->FindInt32("format", &format);
					if (format == edge)
						menu->ItemAt(i)->SetMarked(true);
				}
			}
			if (message->FindInt32("quality", &edge) == B_OK
					&& fQuality->Menu()->ItemAt(edge) != NULL)
				fQuality->Menu()->ItemAt(edge)->SetMarked(true);
			BString name;
			if (message->FindString("cover name", &name) == B_OK) {
				// a file name: no folders, and something left
				name.ReplaceAll("/", "");
				name.Trim();
				fSettings.coverName = name.IsEmpty() ? BString("cover") : name;
			}
			if (message->FindInt32("cover quality", &edge) == B_OK)
				fSettings.coverQuality = std::max((int32)30, std::min((int32)100, edge));
			if (message->FindInt32("cover max kb", &edge) == B_OK)
				fSettings.coverMaxKB = std::max((int32)0, edge);
			if (message->FindBool("use caa", &value) == B_OK)
				fSettings.useCAA = value;
			if (message->FindBool("use itunes", &value) == B_OK)
				fSettings.useITunes = value;
			if (message->FindBool("use deezer", &value) == B_OK)
				fSettings.useDeezer = value;
			if (message->FindInt32("preferred cover", &edge) == B_OK)
				fSettings.preferredCover = edge;
			if (message->FindBool("use discogs", &value) == B_OK)
				fSettings.useDiscogs = value;
			if (message->FindBool("use discogs info", &value) == B_OK)
				fSettings.useDiscogsInfo = value;
			if (message->FindBool("check updates", &value) == B_OK) {
				fSettings.checkUpdates = value;
				_SaveSettings();
			}
			if (message->FindBool("use folder cover", &value) == B_OK)
				fSettings.useFolderCover = value;
			BString token;
			if (message->FindString("discogs token", &token) == B_OK) {
				token.Trim();
				fSettings.discogsToken = token;
				SetDiscogsToken(token);
				fCoverCache.clear();
			}
			if (message->HasBool("use caa") || message->HasBool("use itunes")
					|| message->HasBool("use deezer") || message->HasInt32("preferred cover")
			|| message->HasBool("use discogs") || message->HasBool("use folder cover")
			|| message->HasString("discogs token")) {
				_RebuildCovers();
				_ChooseDefaultCover();
				_FindMoreCovers();
			}
			if (message->FindInt32("mp3 cover", &edge) == B_OK)
				fSettings.mp3CoverEdge = edge;
			if (message->FindInt32("lossless cover", &edge) == B_OK)
				fSettings.losslessCoverEdge = edge;
			fRipDone = false;
			_SaveSettings();
			_UpdatePreview();
			_UpdateControls();
			break;
		}

		case kMsgPrefsCueSheet:
			fSettings.cueSheet = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgPrefsAlbumLog:
			fSettings.albumLog = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case B_GET_PROPERTY:
		case B_SET_PROPERTY:
		case B_EXECUTE_PROPERTY:
			if (!_HandleScript(message))
				BWindow::MessageReceived(message);
			break;

		case kMsgPrefsCTDBRepair:
			fSettings.repairCTDB = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgPrefsCTDB:
			fSettings.checkCTDB = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgPrefsAccurateRip:
			fSettings.checkAccurateRip = message->GetInt32("be:value", 0) != 0;
			break;

		case kMsgPrefsBothNames:
			fSettings.bothNames = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgPrefsExtraTags:
			fSettings.extraTags = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgEjected:
		{
			if (message->GetInt32("status", B_ERROR) != B_OK) {
				BString text(fEjectedOutcome);
				text << " " << B_TRANSLATE("Couldn't eject, so please eject the disc yourself.");
				text.Trim();
				fEjectedOutcome = "";
				fStatus->SetText(text);
				// the disc may have been unmounted before ejecting failed
				_Scan();
			}
			break;
		}

		case kMsgRetryEncodes:
			if (!fRetry.empty() && fRipThread < 0) {
				fRetrying = true;
				_StartRip();
				if (fRipThread < 0)
					fRetrying = false;
			}
			break;

		case kMsgRipAgain:
			_StartRip();
			// whether or not it started, the next Rip is an ordinary one
			fAgain.clear();
			break;

		case kMsgClock:
			if (fRipThread >= 0) {
				fRipTime = system_time() - fRipStarted;
				_ShowStats();
			}
			break;

		case kMsgRipFinished:
			_RipFinished(message);
			break;

		case B_ABOUT_REQUESTED:
			_ShowAbout();
			break;

		default:
			BWindow::MessageReceived(message);
	}
}


bool
MainWindow::QuitRequested()
{
	if (fRipThread >= 0) {
		BAlert* alert = new BAlert("quit",
			B_TRANSLATE("A rip is in progress. Stop it and quit?"),
			B_TRANSLATE("Keep ripping"), B_TRANSLATE("Stop and quit"));
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 0)
			return false;
		fCancel = true;
		status_t result;
		wait_for_thread(fRipThread, &result);
	}
	ForgetRetainedEncodes();
	fSettings.frame = Frame();
	_SaveSettings();
	fTrackWindow->Dismiss();
	return true;
}


void
MainWindow::_ShowAbout()
{
	BAboutWindow* about = new BAboutWindow(B_TRANSLATE_SYSTEM_NAME("CD Masher"),
		"application/x-vnd.OJDorson-CDMasher");
	about->AddDescription(B_TRANSLATE("A CD ripper and encoder for Haiku, inspired by "
		"Scot Hacker's RipEnc."));
	// not AddCopyright(), which adds "All Rights Reserved"
	about->AddExtraInfo(B_TRANSLATE(B_UTF8_COPYRIGHT " 2026 OJ Dorson. MIT License.\n"
		"https://github.com/ojdorson/cdmasher\n"
		"If you build on CD Masher, please credit it in your About window with that "
		"link."));
	about->AddExtraInfo(B_TRANSLATE("Feature requests and feedback: development@thedorsons.com"));
	const char* services[] = {
		B_TRANSLATE("Disc details: MusicBrainz, and gnudb if turned on"),
		B_TRANSLATE("Covers: Cover Art Archive"),
		B_TRANSLATE("Drive offsets and rip accuracy: AccurateRip"),
		NULL
	};
	about->AddText(B_TRANSLATE("Thanks to:"), services);
	const char* software[] = {
		"libcdio-paranoia, from cdparanoia by Monty and Xiph.Org (GPL 3)",
		"TagLib",
		"LAME, FLAC, FFmpeg and curl",
		NULL
	};
	about->AddText(B_TRANSLATE("Built with:"), software);
	// big enough that nothing needs scrolling
	BView* info = about->FindView("info");
	if (info != NULL) {
		float em = be_plain_font->Size();
		info->SetExplicitMinSize(BSize(em * 34, em * 37));
	}
	about->Show();
}


// Any click or key press in the window means someone is looking, so the disc
// waits for them.
void
MainWindow::DispatchMessage(BMessage* message, BHandler* target)
{
	if ((message->what == B_MOUSE_DOWN || message->what == B_KEY_DOWN)
		&& (fAutoGeneration != 0 || fCountdownClock != NULL)) {
		bool counting = fCountdownClock != NULL;
		_PauseAutoRip();
		if (counting)
			fStatus->SetText(B_TRANSLATE("Automatic rip paused. Click Rip when you're ready."));
	}
	BWindow::DispatchMessage(message, target);
}


void
MainWindow::_StartCountdown()
{
	if (!fSettings.ripWhenInserted || fRipThread >= 0 || fAlbum.tracks.empty() || fEdited
		|| fSourcePicked)
		return;
	// without a match the files would be badly named
	if (fSource == SOURCE_DISC) {
		fStatus->SetText(B_TRANSLATE("No match found, so this disc won't rip by itself. "
			"Check the details, then click Rip."));
		return;
	}
	fCountdown = kAutoRipSeconds + 1;
	fHeldSeconds = 0;
	BMessage tick(kMsgCountdown);
	delete fCountdownClock;
	fCountdownClock = new BMessageRunner(BMessenger(this), &tick, 1000000);
	_CountDown();
}


void
MainWindow::_CountDown()
{
	if (fCountdownClock == NULL)
		return;
	if (fCountdown > 0)
		fCountdown--;
	if (fCountdown > 0) {
		BString text;
		text.SetToFormat(B_TRANSLATE("Ripping in %d s. Click or press a key to pause."),
			(int)fCountdown);
		fStatus->SetText(text);
		return;
	}
	// composers and the cover go into the files, so give them a while
	if ((fCoverLoading || fCreditsPending.count(fAlbum.releaseID) > 0)
		&& ++fHeldSeconds <= kAutoRipPatience) {
		fStatus->SetText(B_TRANSLATE("Waiting for the cover and credits before ripping"
			B_UTF8_ELLIPSIS));
		return;
	}
	_PauseAutoRip();
	if (fCoverLoading) {
		fStatus->SetText(B_TRANSLATE("The cover is still loading. Click Rip when it's here."));
		return;
	}
	fStatus->SetText(B_TRANSLATE("Ready."));
	_StartRip();
}


void
MainWindow::_PauseAutoRip()
{
	fAutoGeneration = 0;
	delete fCountdownClock;
	fCountdownClock = NULL;
}


void
MainWindow::_SpinUp()
{
	if (fRipThread < 0 && !fDisc.device.IsEmpty())
		StartThread(SpinUpThread, "spin up", new BString(fDisc.device));
}


void
MainWindow::_Eject()
{
	if (fRipThread >= 0 || fDisc.id.IsEmpty())
		return;
	_PauseAutoRip();
	fEjectedOutcome = "";
	fStatus->SetFont(be_plain_font);
	fStatus->SetText(B_TRANSLATE("Ejecting" B_UTF8_ELLIPSIS));
	EjectRequest* request = new EjectRequest{ fDisc, BMessenger(this) };
	StartThread(EjectThread, "eject disc", request);
}


void
MainWindow::_Scan()
{
	if (fEjectedOutcome.IsEmpty())
		fStatus->SetText(B_TRANSLATE("Reading the disc" B_UTF8_ELLIPSIS));
	fEdited = false;
	BString email;
	if (fSettings.useGnudb && ValidEmail(fSettings.gnudbEmail))
		email = fSettings.gnudbEmail;
	ScanRequest* request = new ScanRequest{ BMessenger(this), ++fScanGeneration, email,
		fSettings.useMusicBrainz, fSettings.useCDText,
		fSettings.useDiscogsInfo && DiscogsReady() };
	StartThread(ScanThread, "disc scan", request);
	_UpdateControls();
}


void
MainWindow::_ClearDisc(const char* status)
{
	fDisc = Disc();
	fDriveName = "";
	TraySetDisc(false, "", "");
	bool ejected = !fEjectedOutcome.IsEmpty();
	if (!ejected) {
		fRipDone = false;
		fStatus->SetFont(be_plain_font);
		fRipStarted = 0;
		fProgress->SetTo(0);
		fAnimation->Reset();
		_ShowStats();
	}
	for (std::vector<Album>& source : fSources)
		source.clear();
	fSource = SOURCE_DISC;
	fMatches.clear();
	fCovers.clear();
	fStatuses.clear();
	fAlbum = Album();
	fMatch = -1;
	fCoverID = "";
	fCoverPath = "";
	fCoverLoading = false;

	for (BTextControl* control : { fArtist, fTitle, fYear, fReleased, fGenre, fDiscNumber,
			fDiscCount })
		control->SetText("");
	fCompilation->SetValue(false);

	fMatchLabel->SetText("");
	_UpdateSources();
	_FillTracks();
	_ShowCover("");
	_UpdatePreview();
	_UpdateControls();
	if (ejected) {
		BString text(fEjectedOutcome);
		text << " " << B_TRANSLATE("Insert the next disc.");
		fStatus->SetText(text);
	} else
		fStatus->SetText(status);
}


// The preferred source if it has anything, or else the first that does.
int32
MainWindow::_BestSource() const
{
	int32 preferred = fSettings.preferredSource;
	if (preferred >= 0 && preferred < SOURCE_COUNT && !fSources[preferred].empty()
		&& _SourceOn(preferred))
		return preferred;
	for (int32 source = 0; source < SOURCE_COUNT; source++) {
		if (!fSources[source].empty() && _SourceOn(source))
			return source;
	}
	return SOURCE_DISC;
}


void
MainWindow::_ShowSource(int32 source)
{
	fSource = source;
	fMatches = fSources[source];
	_ShowMatch(0);
	_UpdateSources();
}


// whether the preferences have this source turned on
bool
MainWindow::_SourceOn(int32 source) const
{
	switch (source) {
		case SOURCE_MUSICBRAINZ:
			return fSettings.useMusicBrainz;
		case SOURCE_GNUDB:
			return fSettings.useGnudb;
		case SOURCE_CDTEXT:
			return fSettings.useCDText;
		case SOURCE_DISCOGS:
			return fSettings.useDiscogsInfo && DiscogsReady();
		default:
			return fSettings.useHaiku;
	}
}


// The menu lists the sources that are turned on, and the one being shown.
void
MainWindow::_UpdateSources()
{
	BMenu* menu = fSourceMenu->Menu();
	menu->RemoveItems(0, menu->CountItems(), true);
	for (int32 source = 0; source < SOURCE_COUNT; source++) {
		if (!_SourceOn(source) && source != fSource)
			continue;
		BString label(SourceName(source));
		int32 count = fSources[source].size();
		if (source != SOURCE_DISC)
			label << " (" << count << ")";
		BMessage* message = new BMessage(kMsgSource);
		message->AddInt32("source", source);
		BMenuItem* item = new BMenuItem(label, message);
		item->SetTarget(this);
		item->SetEnabled(count > 0);
		item->SetMarked(source == fSource);
		menu->AddItem(item);
		if (source == fSource)
			fSourceMenu->MenuBar()->ItemAt(0)->SetLabel(label);
	}
}


void
MainWindow::_SourceArrived(BMessage* message)
{
	std::vector<Album>* found = NULL;
	if (message->FindPointer("releases", (void**)&found) != B_OK)
		return;
	std::vector<Album> matches(*found);
	delete found;
	if (message->GetInt32("generation", 0) != fScanGeneration || fRipThread >= 0)
		return;
	int32 source = message->GetInt32("source", SOURCE_MUSICBRAINZ);
	status_t status = message->GetInt32("status", B_ERROR);
	if (source == fSettings.preferredSource)
		fPreferredAnswered = true;

	if (status != B_OK) {
		if (source == SOURCE_MUSICBRAINZ) {
			fStatus->SetText(status == B_ENTRY_NOT_FOUND
				? B_TRANSLATE("MusicBrainz has no match.")
				: B_TRANSLATE("Couldn't reach MusicBrainz."));
		} else if (source == SOURCE_GNUDB) {
			fStatus->SetText(status == B_ENTRY_NOT_FOUND
				? B_TRANSLATE("gnudb has no match.")
				: status == B_NOT_ALLOWED
					? B_TRANSLATE("gnudb turned the request down. Check your email in "
						"Preferences.")
					: B_TRANSLATE("Couldn't reach gnudb."));
		}
		_StartCountdownIfSettled();
		return;
	}

	if (source == SOURCE_MUSICBRAINZ) {
		BString chosen = fSettings.ChosenRelease(fDisc.id);
		for (size_t i = 1; i < matches.size(); i++) {
			if (matches[i].releaseID == chosen) {
				// to the front, leaving the others in their ranked order
				std::rotate(matches.begin(), matches.begin() + i, matches.begin() + i + 1);
				break;
			}
		}
		fCaaCovers.clear();
		for (const Album& album : matches) {
			if (album.hasCover) {
				BString label("MusicBrainz: ");
				label << album.title;
				if (!album.MatchDescription().IsEmpty())
					label << " (" << album.MatchDescription() << ")";
				fCaaCovers.push_back({ album.releaseID, label, 0 });
			}
		}
		fStatus->SetText(B_TRANSLATE("Ready."));
	}
	if (source == SOURCE_DISCOGS) {
		// Discogs often lists no durations, but the disc knows its own
		for (Album& album : matches) {
			if (album.tracks.size() != fDisc.info.tracks.size())
				continue;
			for (size_t i = 0; i < album.tracks.size(); i++) {
				if (album.tracks[i].length <= 0)
					album.tracks[i].length = fDisc.info.tracks[i].length;
				album.tracks[i].frames = fDisc.info.tracks[i].frames;
				album.tracks[i].startFrame = fDisc.info.tracks[i].startFrame;
				album.tracks[i].path = fDisc.info.tracks[i].path;
			}
		}
	}
	fSources[source] = matches;

	// only MusicBrainz knows an album's first release, so the others borrow it
	if (!fSources[SOURCE_MUSICBRAINZ].empty()) {
		const BString& year = fSources[SOURCE_MUSICBRAINZ].front().year;
		for (int32 other : { (int32)SOURCE_GNUDB, (int32)SOURCE_CDTEXT, (int32)SOURCE_DISCOGS }) {
			for (Album& album : fSources[other]) {
				if (album.year.IsEmpty())
					album.year = year;
			}
		}
	}

	// edits and a source picked by hand are left alone
	int32 best = _BestSource();
	if (!fEdited && !fSourcePicked && best != fSource)
		_ShowSource(best);
	else
		_UpdateSources();
	// covers come from every source, whichever album-info source is shown
	if (source == SOURCE_MUSICBRAINZ) {
		_RebuildCovers();
		_ChooseDefaultCover();
		_FindMoreCovers();
	}
	_UpdateControls();
	_StartCountdownIfSettled();
}


// Starts the countdown once no later answer could change what's shown: the
// preferred source has found something, or it has found nothing and another
// source has. Slower sources carry on without holding it up.
void
MainWindow::_StartCountdownIfSettled()
{
	if (fAutoGeneration != fScanGeneration || !fPreferredAnswered)
		return;
	int32 preferred = fSettings.preferredSource;
	bool settled = preferred >= 0 && preferred < SOURCE_DISC && !fSources[preferred].empty();
	// MusicBrainz stands in for a preferred source with nothing
	settled = settled || !fSources[SOURCE_MUSICBRAINZ].empty();
	if (settled) {
		fAutoGeneration = 0;
		_StartCountdown();
	}
}


void
MainWindow::_ShowMatch(int32 index)
{
	std::vector<bool> selected;
	for (const Track& track : fAlbum.tracks)
		selected.push_back(track.selected);
	bool sameDisc = !fRows.empty() && selected.size() == fMatches[index].tracks.size();

	fRipDone = false;
	fMatch = index;
	fAlbum = fMatches[index];
	if (sameDisc) {
		for (size_t i = 0; i < selected.size(); i++)
			fAlbum.tracks[i].selected = selected[i];
	}
	fEdited = false;

	fArtist->SetText(fAlbum.artist);
	fTitle->SetText(fAlbum.title);
	TraySetDisc(!fDisc.id.IsEmpty(), fAlbum.artist, fAlbum.title);
	fYear->SetText(fAlbum.year);
	fReleased->SetText(fAlbum.releaseDate);
	fGenre->SetText(fAlbum.genre);
	fDiscNumber->SetText(BString() << fAlbum.disc);
	fDiscCount->SetText(BString() << fAlbum.discCount);
	fCompilation->SetValue(fAlbum.compilation);

	BString text;
	text.SetToFormat(B_TRANSLATE("Match %d of %d"), (int)index + 1, (int)fMatches.size());
	BString release;
	if (fSource == SOURCE_CDTEXT)
		release = B_TRANSLATE("Text stored on the disc");
	else if (fSource == SOURCE_DISC)
		release = B_TRANSLATE("What Haiku shows for the disc");
	else
		release = fAlbum.MatchDescription();
	if (!release.IsEmpty())
		text << ": " << release;
	fMatchLabel->SetText(text);
	fMatchLabel->SetToolTip(text.String());

	_FillTracks();
	_LoadCredits();
	_RebuildCovers();
	_ChooseDefaultCover();
	_FindMoreCovers();
	_UpdatePreview();
	_UpdateControls();
}


void
MainWindow::_SwitchMatch(int32 step)
{
	int32 count = fMatches.size();
	if (count < 2 || fRipThread >= 0)
		return;
	if (fEdited) {
		BAlert* alert = new BAlert("edits",
			B_TRANSLATE("Showing another match discards your edits."),
			B_TRANSLATE("Cancel"), B_TRANSLATE("Discard edits"));
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 0)
			return;
	}
	const int32 next = (fMatch + step + count) % count;
	fCoverPinned = false;
	// saved first, so the label can say it's remembered
	if (!fMatches[next].releaseID.IsEmpty()) {
		fSettings.SetChosenRelease(fDisc.id, fMatches[next].releaseID);
		_SaveSettings();
	}
	_ShowMatch(next);
}


bool
MainWindow::_ReadFields()
{
	if (fMatch < 0)
		return false;

	bool changed = false;
	auto text = [&](BString& value, BTextControl* control) {
		if (value != control->Text()) {
			value = control->Text();
			changed = true;
		}
	};
	text(fAlbum.artist, fArtist);
	text(fAlbum.title, fTitle);
	text(fAlbum.year, fYear);
	text(fAlbum.releaseDate, fReleased);
	text(fAlbum.genre, fGenre);

	int32 disc = std::max(1, atoi(fDiscNumber->Text()));
	int32 count = std::max((int)disc, atoi(fDiscCount->Text()));
	bool compilation = fCompilation->Value() == B_CONTROL_ON;
	if (disc != fAlbum.disc || count != fAlbum.discCount || compilation != fAlbum.compilation) {
		fAlbum.disc = disc;
		fAlbum.discCount = count;
		fAlbum.compilation = compilation;
		changed = true;
	}
	return changed;
}


void
MainWindow::_FillTracks()
{
	int32 current = _SelectedTrack();
	fTracks->Clear();
	fRows.clear();
	for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
		BRow* row = new BRow();
		for (int32 column = kColumnRip; column <= kColumnISRC; column++)
			row->SetField(new BStringField(""), column);
		fTracks->AddRow(row);
		fRows.push_back(row);
		_UpdateRow(i);
	}
	if (!fRows.empty()) {
		current = current >= 0 && current < (int32)fRows.size() ? current : 0;
		fTracks->AddToSelection(fRows[current]);
	}
	_ShowTrack();
}


void
MainWindow::_UpdateRow(int32 index)
{
	const Track& track = fAlbum.tracks[index];
	BRow* row = fRows[index];
	int32 seconds = track.length / 1000000;
	BString length;
	length.SetToFormat("%" B_PRId32 ":%02" B_PRId32, seconds / 60, seconds % 60);

	auto set = [&](int32 column, const char* text) {
		static_cast<BStringField*>(row->GetField(column))->SetString(text);
	};
	set(kColumnRip, track.selected ? "✔" : "");
	set(kColumnNumber, BString() << track.number);
	set(kColumnTitle, track.title);
	set(kColumnArtist, track.artist);
	set(kColumnComposer, track.composer);
	set(kColumnISRC, track.isrc);
	set(kColumnLength, length);
	set(kColumnStatus, index < (int32)fStatuses.size() ? fStatuses[index].String() : "");
	fTracks->UpdateRow(row);
}


int32
MainWindow::_SelectedTrack() const
{
	BRow* row = fTracks->CurrentSelection();
	for (size_t i = 0; row != NULL && i < fRows.size(); i++) {
		if (fRows[i] == row)
			return i;
	}
	return -1;
}


void
MainWindow::_OpenTrackWindow()
{
	if (_SelectedTrack() < 0)
		return;
	if (fTrackWindow->IsHidden()) {
		if (fTrackWindow->Frame().left < 1)
			fTrackWindow->MoveTo(Frame().left + 60, Frame().top + 100);
		fTrackWindow->Show();
	}
	fTrackWindow->Activate();
}


void
MainWindow::_StepTrack(int32 step)
{
	int32 index = _SelectedTrack() + step;
	if (index < 0 || index >= (int32)fRows.size())
		return;
	fTracks->DeselectAll();
	fTracks->AddToSelection(fRows[index]);
	fTracks->ScrollTo(fRows[index]);
}


void
MainWindow::_ShowTrack()
{
	BAutolock trackLock(fTrackWindow);
	int32 index = _SelectedTrack();
	BString info;
	if (index >= 0) {
		const Track& track = fAlbum.tracks[index];
		int32 seconds = track.length / 1000000;
		info.SetToFormat(B_TRANSLATE("Track %d of %d  ·  %d:%02d"), (int)index + 1,
			(int)fAlbum.tracks.size(), (int)(seconds / 60), (int)(seconds % 60));
		if (!track.isrc.IsEmpty())
			info << "  ·  ISRC " << track.isrc;
		if (index < (int32)fStatuses.size() && !fStatuses[index].IsEmpty())
			info << "  ·  " << fStatuses[index];
	}
	fTrackInfo->SetText(info);
	if (fTrackWindow != NULL && fTrackWindow->Lock()) {
		fTrackWindow->SetTitle(index >= 0 ? fAlbum.tracks[index].title.String()
			: B_TRANSLATE("Track"));
		fTrackWindow->Unlock();
	}
	fTrackTitle->SetText(index >= 0 ? fAlbum.tracks[index].title.String() : "");
	fTrackArtist->SetText(index >= 0 ? fAlbum.tracks[index].artist.String() : "");
	fTrackComposer->SetText(index >= 0 ? fAlbum.tracks[index].composer.String() : "");
}


void
MainWindow::_SelectCover(const BString& releaseID)
{
	fCover = -1;
	for (size_t i = 0; i < fCovers.size(); i++) {
		if (fCovers[i] == releaseID)
			fCover = i;
	}
	fCoverPath = "";
	fCoverID = releaseID;
	fCoverLoading = !releaseID.IsEmpty();
	_UpdateControls();
	if (releaseID.IsEmpty()) {
		_ShowCover("");
		return;
	}
	fCoverView->SetBitmap(NULL, B_TRANSLATE("Loading" B_UTF8_ELLIPSIS));
	fCoverInfo->SetText("");
	CoverRequest* request = new CoverRequest{ BMessenger(this), releaseID };
	StartThread(CoverThread, "cover fetch", request);
}


void
MainWindow::_StepCover(int32 step)
{
	int32 count = fCovers.size();
	if (count == 0 || fRipThread >= 0)
		return;
	int32 next = fCover < 0 ? 0 : (fCover + step + count) % count;
	fCoverPinned = true;
	_SelectCover(fCovers[next]);
}


void
MainWindow::_ShowCover(const BString& path)
{
	BBitmap* bitmap = path.IsEmpty() ? NULL : BTranslationUtils::GetBitmap(path.String());
	BString info;
	off_t size = 0;
	if (bitmap != NULL && BEntry(path.String()).GetSize(&size) == B_OK) {
		char magic[4] = {};
		BFile(path.String(), B_READ_ONLY).Read(magic, sizeof(magic));
		const char* type = memcmp(magic, "\x89PNG", 4) == 0 ? "PNG"
			: (uint8)magic[0] == 0xff ? "JPEG" : B_TRANSLATE("Image");
		char readable[32];
		string_for_size(size, readable, sizeof(readable));
		info.SetToFormat("%d × %d · %s · %s", (int)bitmap->Bounds().IntegerWidth() + 1,
			(int)bitmap->Bounds().IntegerHeight() + 1, type, readable);
	}
	if (fCover >= 0 && !fCoverID.IsEmpty()) {
		BString position;
		position.SetToFormat(B_TRANSLATE("%d of %d"), (int)fCover + 1, (int)fCovers.size());
		if (!info.IsEmpty())
			position << " · " << info;
		info = position;
	} else if (fCoverID.IsEmpty() && !path.IsEmpty() && !info.IsEmpty())
		info.Prepend(BString(B_TRANSLATE("Yours")) << " · ");
	fCoverInfo->SetText(path.IsEmpty() ? B_TRANSLATE("Drop an image here")
		: B_TRANSLATE("Click to see options"));
	fCoverInfo->SetToolTip(info.String());
	{
		BString tip(info);
		tip << B_TRANSLATE("\nClick to see it large, step through the other covers, or "
			"use your own image.");
		fCoverView->SetToolTip(path.IsEmpty() ? B_TRANSLATE("Drop an image file here to use it")
			: tip.String());
	}

	fCoverView->SetBitmap(bitmap, B_TRANSLATE("No cover"));
}


// Every cover on offer, in the order set in Preferences: the shown album's own first
// within its source, and the preferred source ahead of the others.
void
MainWindow::_RebuildCovers()
{
	std::vector<CoverEntry> groups[5];
	for (const CoverEntry& entry : fCaaCovers) {
		if (entry.id == fAlbum.releaseID)
			groups[0].insert(groups[0].begin(), entry);
		else
			groups[0].push_back(entry);
	}
	if (!fSettings.useCAA)
		groups[0].clear();
	for (const CoverEntry& entry : fWebCovers) {
		bool on = entry.group == 1 ? fSettings.useITunes : entry.group == 2
			? fSettings.useDeezer : fSettings.useDiscogs;
		if (on)
			groups[entry.group].push_back(entry);
	}
	if (fSettings.useFolderCover)
		groups[4] = fFolderCovers;

	const int32 first = std::max((int32)0, std::min((int32)3, fSettings.preferredCover));
	std::vector<int32> order = { first };
	for (int32 group = 0; group < 5; group++)
		order.push_back(group);
	fCovers.clear();
	fCoverLabels.clear();
	for (int32 group : order) {
		for (const CoverEntry& entry : groups[group]) {
			if (fCoverLabels.count(entry.id) > 0)
				continue;
			fCovers.push_back(entry.id);
			fCoverLabels[entry.id] = entry.label;
		}
	}
	fCover = -1;
	for (size_t i = 0; i < fCovers.size(); i++) {
		if (fCovers[i] == fCoverID)
			fCover = i;
	}
}


// The cover follows the album-info match shown: its own picture if it has one, or else the
// best from the preferred source. Only a pick made by hand stays until the match changes.
void
MainWindow::_ChooseDefaultCover()
{
	if (fCoverPinned)
		return;
	BString want;
	if (fCoverLabels.count(fAlbum.releaseID) > 0)
		want = fAlbum.releaseID;
	else if (!fCovers.empty())
		want = fCovers.front();
	if (want != fCoverID)
		_SelectCover(want);
	_UpdateControls();
}


void
MainWindow::_ApplyCoverHits(const BMessage* found)
{
	fWebCovers.clear();
	for (int32 i = 0; found->HasString("url", i); i++) {
		fWebCovers.push_back({ found->GetString("url", i, ""), found->GetString("label", i, ""),
			found->GetInt32("group", i, 1) });
	}
	_RebuildCovers();
	_ChooseDefaultCover();
}


// Asks the other cover services about the album shown, and looks for a picture already in
// its folder.
void
MainWindow::_FindMoreCovers()
{
	fFolderCovers.clear();
	if (!fAlbum.tracks.empty()) {
		static const char* kNames[] = { "cover", "folder", "front", "Cover", "Folder", "Front" };
		for (int32 row = 0; row < kRows && fFolderCovers.empty(); row++) {
			const FormatSettings& format = fSettings.formats[_RowFormat(row)];
			if (format.folder.IsEmpty())
				continue;
			Output output;
			output.format = _RowFormat(row);
			output.folder = format.folder;
			output.names = fSettings.names;
			BPath album(OutputPath(fAlbum, fAlbum.tracks[0], output).String());
			if (album.GetParent(&album) != B_OK)
				continue;
			for (const char* name : kNames) {
				for (const char* extension : { ".jpg", ".jpeg", ".png" }) {
					BString file(album.Path());
					file << "/" << name << extension;
					if (BEntry(file.String()).Exists())
						fFolderCovers.push_back({ file, BString("Album folder: ")
							<< name << extension, 4 });
				}
			}
		}
	}

	const bool iTunes = fSettings.useITunes;
	const bool deezer = fSettings.useDeezer;
	const bool discogs = fSettings.useDiscogs && DiscogsReady();
	if ((!iTunes && !deezer && !discogs) || fAlbum.title.IsEmpty() || fRipThread >= 0) {
		fWebCovers.clear();
		_RebuildCovers();
		_ChooseDefaultCover();
		return;
	}
	BString key;
	key << fAlbum.artist << "|" << fAlbum.title << "|" << iTunes << deezer << discogs;
	std::map<BString, BMessage>::iterator cached = fCoverCache.find(key);
	if (cached != fCoverCache.end()) {
		_ApplyCoverHits(&cached->second);
		return;
	}
	_RebuildCovers();
	_ChooseDefaultCover();
	StartThread(CoverSearchThread, "cover search", new CoverSearch{ BMessenger(this),
		fScanGeneration, key, fAlbum.artist, fAlbum.title, iTunes, deezer, discogs });
}


void
MainWindow::_LoadCredits()
{
	const BString& release = fAlbum.releaseID;
	if (release.IsEmpty() || !fCreditsRequested.insert(release).second)
		return;
	fCreditsPending.insert(release);
	CreditsRequest* request = new CreditsRequest{ BMessenger(this), release, fAlbum.disc,
		fAlbum.tracks.size(), HasHiddenTrack(fAlbum.tracks) };
	StartThread(CreditsThread, "credits fetch", request);
}


// Arrives after the match is on screen, so it only fills what is still empty.
void
MainWindow::_CreditsLoaded(BMessage* message)
{
	BString release = message->GetString("release", "");
	fCreditsPending.erase(release);
	if (message->GetInt32("status", B_ERROR) != B_OK) {
		// try again the next time this match is shown
		fCreditsRequested.erase(release);
		return;
	}

	auto fill = [&](Album& album) {
		if (album.releaseID != release)
			return false;
		for (size_t i = 0; i < album.tracks.size(); i++) {
			if (album.tracks[i].composer.IsEmpty())
				album.tracks[i].composer = message->GetString("composer", i, "");
			if (album.tracks[i].isrc.IsEmpty())
				album.tracks[i].isrc = message->GetString("isrc", i, "");
		}
		return true;
	};
	for (Album& album : fMatches)
		fill(album);
	for (Album& album : fSources[SOURCE_MUSICBRAINZ])
		fill(album);
	if (fill(fAlbum) && fRows.size() == fAlbum.tracks.size()) {
		for (size_t i = 0; i < fRows.size(); i++)
			_UpdateRow(i);
		_ShowTrack();
	}
}


Format
MainWindow::_RowFormat(int32 row) const
{
	return row == 0 ? fSettings.lossyFormat : fSettings.losslessFormat;
}


void
MainWindow::_FillQualities()
{
	BMenu* menu = fQuality->Menu();
	while (menu->CountItems() > 0)
		delete menu->RemoveItem((int32)0);
	int32 count;
	const Quality* qualities = Qualities(fSettings.lossyFormat, count);
	int32 chosen = fSettings.quality[fSettings.lossyFormat];
	if (chosen < 0 || chosen >= count)
		chosen = 0;
	for (int32 i = 0; i < count; i++) {
		BMenuItem* item = new BMenuItem(B_TRANSLATE_NOCOLLECT(qualities[i].label),
			new BMessage(kMsgOutputChanged));
		menu->AddItem(item);
		item->SetTarget(this);
		item->SetMarked(i == chosen);
	}
}


void
MainWindow::_UpdateFolders()
{
	for (int32 row = 0; row < kRows; row++) {
		const BString& folder = fSettings.formats[_RowFormat(row)].folder;
		BString tip(folder.IsEmpty()
			? B_TRANSLATE("No folder chosen yet. Set it in Preferences, or when you rip.")
			: B_TRANSLATE("Saved to: "));
		tip << folder;
		fFormat[row]->SetToolTip(tip.String());
	}
}


void
MainWindow::_UpdatePreview()
{
	BAutolock trackLock(fTrackWindow);
	BString text;
	int32 index = std::max((int32)0, _SelectedTrack());
	// lossless first, as in the window
	for (int32 row = kRows - 1; row >= 0 && index < (int32)fAlbum.tracks.size(); row--) {
		if (fEnabled[row]->Value() != B_CONTROL_ON)
			continue;
		Output output;
		output.format = _RowFormat(row);
		output.folder = fSettings.formats[output.format].folder;
		output.names = fSettings.names;
		if (output.folder.IsEmpty()) {
			text.SetToFormat(B_TRANSLATE("No %s folder yet. You'll be asked for one when "
				"you rip."), FormatName(output.format));
		} else
			text = OutputPath(fAlbum, fAlbum.tracks[index], output);
		break;
	}
	fPreview->SetText(text);
	fPreview->SetToolTip(text.String());
}


void
MainWindow::_UpdateControls()
{
	BAutolock trackLock(fTrackWindow);
	bool ripping = fRipThread >= 0;
	bool disc = !fAlbum.tracks.empty();
	bool tracks = false;
	for (const Track& track : fAlbum.tracks)
		tracks = tracks || track.selected;
	bool formats = false;
	for (BCheckBox* box : fEnabled)
		formats = formats || box->Value() == B_CONTROL_ON;
	formats = formats || fImage->Value() == B_CONTROL_ON;
	// the image holds the whole disc, so with nothing else on, no track needs to be ticked
	tracks = tracks || (fImage->Value() == B_CONTROL_ON && fEnabled[0]->Value() != B_CONTROL_ON
		&& fEnabled[1]->Value() != B_CONTROL_ON);
	fImage->SetEnabled(!ripping);

	fSourceMenu->SetEnabled(!ripping && disc);
	fEjectButton->SetEnabled(!ripping && disc);
	BMenuItem* eject = KeyMenuBar()->FindItem(kMsgEjectDisc);
	if (eject != NULL)
		eject->SetEnabled(!ripping && disc);
	BMenuItem* retry = KeyMenuBar()->FindItem(kMsgRetryEncodes);
	if (retry != NULL)
		retry->SetEnabled(!ripping && disc && !fRetry.empty() && fRetryDisc == fDisc.id);
	fPreviousMatch->SetEnabled(!ripping && fMatches.size() > 1);
	fNextMatch->SetEnabled(!ripping && fMatches.size() > 1);
	// a lone cover is only somewhere to go when another picture is showing
	for (BTextControl* control : { fArtist, fTitle, fYear, fReleased, fGenre, fDiscNumber,
			fDiscCount, fTrackTitle, fTrackArtist, fTrackComposer })
		control->SetEnabled(!ripping && disc);
	fCompilation->SetEnabled(!ripping && disc);
	for (BStringView* view : { fOutputLabel, fPreview }) {
		view->SetHighUIColor(B_PANEL_TEXT_COLOR, ripping ? B_DISABLED_LABEL_TINT : B_NO_TINT);
		view->Invalidate();
	}
	for (int32 row = 0; row < kRows; row++) {
		// an unchecked group's settings are greyed
		bool on = !ripping && fEnabled[row]->Value() == B_CONTROL_ON;
		fEnabled[row]->SetEnabled(!ripping);
		fFormat[row]->SetEnabled(on);
	}
	bool lossyOn = !ripping && fEnabled[0]->Value() == B_CONTROL_ON;
	fQuality->SetEnabled(lossyOn);
	fCareful->SetEnabled(!ripping);
	fRip->SetEnabled(!ripping && !fCoverLoading && disc && tracks && formats);
	fStop->SetEnabled(ripping);
	fRip->SetLabel(ripping ? B_TRANSLATE("Ripping" B_UTF8_ELLIPSIS)
		: fRipDone ? B_TRANSLATE("Rip again") : B_TRANSLATE("Rip"));
}


void
MainWindow::_ChooseFolder(int32 format)
{
	delete fFolderPanel;
	BMessage message(kMsgFolderChosen);
	message.AddInt32("format", format);
	BMessenger target(this);
	fFolderPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL, B_DIRECTORY_NODE, false,
		&message);
	fFolderPanel->SetButtonLabel(B_DEFAULT_BUTTON, B_TRANSLATE("Choose"));
	fFolderPanel->Show();
}


void
MainWindow::_SetFolder(int32 format, const entry_ref& ref)
{
	BEntry entry(&ref, true);
	if (!entry.IsDirectory())
		return;
	BPath path(&entry);
	fSettings.formats[format].folder = path.Path();
	fSettings.formats[format].volume = VolumeName(path.Path());
	_UpdateFolders();
	_SendPreferences();
	_UpdatePreview();
	_SaveSettings();
}


void
MainWindow::_HandleDrop(BMessage* message)
{
	entry_ref ref;
	if (message->FindRef("refs", &ref) != B_OK || fRipThread >= 0)
		return;
	BPoint where = message->DropPoint();
	for (int32 row = 0; row < kRows; row++) {
		for (BView* view : { (BView*)fEnabled[row], (BView*)fFormat[row] }) {
			if (view->Bounds().Contains(view->ConvertFromScreen(where))) {
				_SetFolder(_RowFormat(row), ref);
				return;
			}
		}
	}
}


// A missing folder may mean a missing drive, so only folders in the home
// directory are ever created here.
bool
MainWindow::_PrepareFolders(const RipJob& job)
{
	// AAC and Apple Lossless files have the same names
	for (size_t a = 0; a < job.outputs.size(); a++) {
		for (size_t b = a + 1; b < job.outputs.size(); b++) {
			BEntry first(job.outputs[a].folder.String(), true);
			BEntry second(job.outputs[b].folder.String(), true);
			if (job.outputs[a].format != FORMAT_IMAGE && job.outputs[b].format != FORMAT_IMAGE
				&& strcmp(Extension(job.outputs[a].format), Extension(job.outputs[b].format)) == 0
				&& (job.outputs[a].folder == job.outputs[b].folder
					|| (first.Exists() && first == second))) {
				(new BAlert("same folder", B_TRANSLATE("AAC and Apple Lossless files would "
					"have the same names. Choose a different folder for one of them."),
					B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT))
					->Go(NULL);
				return false;
			}
		}
	}

	std::map<dev_t, off_t> needed;
	for (const Output& output : job.outputs) {
		const FormatSettings& format = fSettings.formats[output.format];
		BString problem;
		BEntry entry(output.folder.String(), true);
		if (output.folder.IsEmpty()) {
			problem.SetToFormat(B_TRANSLATE("No folder is chosen for %s files yet."),
				FormatName(output.format));
		} else if (!entry.Exists()) {
			if (!output.folder.StartsWith("/boot/home/")
				|| create_directory(output.folder.String(), 0755) != B_OK) {
				problem.SetToFormat(B_TRANSLATE("The folder \"%s\" doesn't exist. Is its "
					"drive mounted?"), output.folder.String());
			}
		} else if (!format.volume.IsEmpty() && VolumeName(output.folder) != format.volume) {
			problem.SetToFormat(B_TRANSLATE("\"%s\" is no longer on the drive \"%s\". "
				"Mount that drive, or choose the folder again."), output.folder.String(),
				format.volume.String());
		}
		if (!problem.IsEmpty()) {
			BString label;
			label.SetToFormat(B_TRANSLATE("Choose %s folder" B_UTF8_ELLIPSIS),
				FormatName(output.format));
			BAlert* alert = new BAlert("folder", problem, B_TRANSLATE("Cancel"),
				label.String(), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 1) {
				_ChooseFolder(output.format);
				fRipAfterFolder = true;
			}
			return false;
		}

		if (problem.IsEmpty()) {
			entry.SetTo(output.folder.String(), true);
			entry_ref ref;
			entry.GetRef(&ref);
			for (const Track& track : job.album.tracks) {
				if (!track.selected)
					continue;
				needed[ref.device] += track.length / 1000000 * kRates[output.format];
				off_t cover = 0;
				int32 edge = IsLossy(output.format)
					? job.mp3CoverEdge : job.losslessCoverEdge;
				if (edge >= 0 && !job.coverPath.IsEmpty()
					&& BEntry(job.coverPath.String()).GetSize(&cover) == B_OK)
					needed[ref.device] += cover;
			}
			if (BVolume(ref.device).FreeBytes() < needed[ref.device]) {
				problem.SetToFormat(B_TRANSLATE("There isn't enough free space for \"%s\"."),
					output.folder.String());
			}
		}

		if (!problem.IsEmpty()) {
			(new BAlert("folder", problem, B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
				B_WARNING_ALERT))->Go(NULL);
			return false;
		}
	}
	return true;
}


void
MainWindow::_ShowLibrary()
{
	if (!fLibraryWindow.IsValid()) {
		LibraryWindow* window = new LibraryWindow(BMessenger(this), fSettings.skippedDrives);
		fLibraryWindow = BMessenger(window);
		window->Show();
	}
	fLibraryWindow.SendMessage(kMsgLibraryShow);
}


// Building the window takes most of a second, so it is built on another thread as the app
// starts and kept (hidden when closed) for the next time.
struct PreferencesBuild {
	BMessenger	target;
	bool		welcome;
	BMessage	offsets;
	BMessage	sources;
	BMessage	warmUpChoices;
	bool		warmUp;
	bool		careful;
};


static int32
BuildPreferencesThread(void* data)
{
	PreferencesBuild* build = static_cast<PreferencesBuild*>(data);
	PreferencesWindow* window = new PreferencesWindow(build->target, build->welcome,
		build->offsets, build->sources, build->warmUpChoices, build->warmUp, build->careful);
	// starts its thread without showing it; the creating thread otherwise keeps it locked
	window->Hide();
	window->Show();
	BMessage built(kMsgPrefsBuilt);
	built.AddMessenger("window", BMessenger(window));
	build->target.SendMessage(&built);
	delete build;
	return 0;
}


void
MainWindow::_BuildPreferences(bool welcome)
{
	if (fPreferencesWindow.IsValid() || fPreferencesBuilding)
		return;
	fPreferencesBuilding = true;
	PreferencesBuild* build = new PreferencesBuild{ BMessenger(this), welcome,
		fSettings.driveOffsets, fSettings.offsetSources, fSettings.driveWarmUp,
		fSettings.warmUp, fSettings.carefulRead };
	StartThread(BuildPreferencesThread, "build preferences", build);
}


void
MainWindow::_ShowPreferences(bool welcome)
{
	if (!fPreferencesWindow.IsValid()) {
		// still being built: it opens the moment it is ready
		fPreferencesWanted = true;
		_BuildPreferences(welcome);
		return;
	}
	_SendPreferences();
	fPreferencesWindow.SendMessage(kMsgPrefsShow);
}


void
MainWindow::_SendPreferences()
{
	if (!fPreferencesWindow.IsValid())
		return;
	BMessage message(kMsgPrefsUpdate);
	for (const FormatSettings& format : fSettings.formats)
		message.AddString("folder", format.folder);
	message.AddString("layout source", fSettings.layoutSource);
	message.AddBool("apply layout", fSettings.applyLayout);
	message.AddBool("cue sheet", fSettings.cueSheet);
	message.AddString("album pattern", fSettings.names.album);
	message.AddString("compilation pattern", fSettings.names.compilation);
	if (!fAlbum.tracks.empty()) {
		const Track& track = fAlbum.tracks[std::max((int32)0, _SelectedTrack())];
		message.AddString("sample artist", fAlbum.artist);
		message.AddString("sample album", fAlbum.title);
		message.AddString("sample year", fAlbum.year);
		message.AddString("sample genre", fAlbum.genre);
		message.AddString("sample title", track.title);
		message.AddString("sample track artist", track.artist);
		message.AddString("sample composer", track.composer);
		message.AddString("sample isrc", track.isrc);
		message.AddInt64("sample length", track.length);
		message.AddString("sample release date", fAlbum.releaseDate);
		message.AddString("sample label", fAlbum.label);
		message.AddString("sample catalog", fAlbum.catalog);
		message.AddString("sample country", fAlbum.country);
		message.AddString("sample barcode", fAlbum.barcode);
	}
	message.AddBool("album log", fSettings.albumLog);
	message.AddBool("extra tags", fSettings.extraTags);
	message.AddBool("both names", fSettings.bothNames);
	message.AddBool("accuraterip", fSettings.checkAccurateRip);
	message.AddBool("ctdb", fSettings.checkCTDB);
	message.AddBool("ctdb repair", fSettings.repairCTDB);
	message.AddInt32("preferred", fSettings.preferredSource);
	message.AddBool("gnudb", fSettings.useGnudb);
	message.AddBool("musicbrainz", fSettings.useMusicBrainz);
	message.AddBool("cdtext", fSettings.useCDText);
	message.AddBool("haiku", fSettings.useHaiku);
	message.AddString("email", fSettings.gnudbEmail);
	message.AddBool("careful", fSettings.carefulRead);
	message.AddBool("lossy on", fEnabled[0]->Value() == B_CONTROL_ON);
	message.AddBool("lossless on", fEnabled[1]->Value() == B_CONTROL_ON);
	message.AddInt32("lossy format", fSettings.lossyFormat);
	message.AddInt32("lossless format", fSettings.losslessFormat);
	for (int32 i = 0; i < fQuality->Menu()->CountItems(); i++)
		message.AddString("quality label", fQuality->Menu()->ItemAt(i)->Label());
	{
		BMenuItem* marked = fQuality->Menu()->FindMarked();
		message.AddInt32("quality", marked != NULL ? fQuality->Menu()->IndexOf(marked) : 0);
	}
	message.AddBool("eject", fSettings.ejectWhenDone);
	message.AddBool("autorip", fSettings.ripWhenInserted);
	message.AddBool("image", fSettings.formats[FORMAT_IMAGE].enabled);
	message.AddBool("id3v1", fSettings.id3v1);
	message.AddInt32("mp3 cover", fSettings.mp3CoverEdge);
	message.AddInt32("lossless cover", fSettings.losslessCoverEdge);
	message.AddBool("save cover", fSettings.saveCover);
	message.AddString("cover name", fSettings.coverName);
	message.AddInt32("cover quality", fSettings.coverQuality);
	message.AddInt32("cover max kb", fSettings.coverMaxKB);
	message.AddBool("use caa", fSettings.useCAA);
	message.AddBool("use itunes", fSettings.useITunes);
	message.AddBool("use deezer", fSettings.useDeezer);
	message.AddBool("use discogs", fSettings.useDiscogs);
	message.AddBool("use discogs info", fSettings.useDiscogsInfo);
	message.AddBool("check updates", fSettings.checkUpdates);
	message.AddBool("use folder cover", fSettings.useFolderCover);
	message.AddString("discogs token", fSettings.discogsToken);
	message.AddInt32("preferred cover", fSettings.preferredCover);
	fPreferencesWindow.SendMessage(&message);
}


void
MainWindow::_ChooseLayoutFolder(uint32 what, const char* label)
{
	delete fLayoutPanel;
	BMessage message(what);
	BMessenger target(this);
	fLayoutPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL, B_DIRECTORY_NODE, false,
		&message);
	fLayoutPanel->SetButtonLabel(B_DEFAULT_BUTTON, label);
	fLayoutPanel->Show();
}


void
MainWindow::_CopyLayout(const entry_ref& ref)
{
	BEntry entry(&ref, true);
	BPath path(&entry);
	BMessage layout;
	status_t status = ReadLayout(path.Path(), layout);
	if (status != B_OK) {
		BString text;
		text.SetToFormat(B_TRANSLATE("Tracker hasn't saved a layout on \"%s\" yet. Open "
			"it, arrange the columns, close its window, and try again."), path.Path());
		(new BAlert("layout", text, B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	if (!HasMusicColumns(layout)) {
		BString text;
		text.SetToFormat(B_TRANSLATE("The saved layout of \"%s\" has no music columns, such "
			"as Artist or Track.\n\nIf you added some, close that folder's window so Tracker "
			"saves them, then copy it again."), path.Path());
		BAlert* alert = new BAlert("layout", text, B_TRANSLATE("Cancel"),
			B_TRANSLATE("Use anyway"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() != 1)
			return;
	}
	fSettings.layout = layout;
	fSettings.layoutSource = path.Path();
	_SaveSettings();
	_SendPreferences();
}


void
MainWindow::_ApplyLayoutBelow(const entry_ref& ref)
{
	BEntry entry(&ref, true);
	BPath path(&entry);
	BStringList folders;
	FindAudioFolders(path.Path(), folders);
	if (folders.IsEmpty()) {
		(new BAlert("layout", B_TRANSLATE("No folders there contain audio files."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}

	int32 custom = 0;
	for (int32 i = 0; i < folders.CountStrings(); i++)
		custom += HasLayout(folders.StringAt(i)) ? 1 : 0;
	BString text;
	text.SetToFormat(B_TRANSLATE("Folders containing audio: %d.\nThose that already have "
		"a layout, which will be replaced: %d.\n\nFolders without audio files aren't "
		"changed. Close their Tracker windows first, or Tracker will save the old layout "
		"again."), (int)folders.CountStrings(), (int)custom);
	BAlert* alert = new BAlert("layout", text, B_TRANSLATE("Cancel"), B_TRANSLATE("Apply"));
	alert->SetShortcut(0, B_ESCAPE);
	if (alert->Go() != 1)
		return;

	int32 failed = 0;
	for (int32 i = 0; i < folders.CountStrings(); i++)
		failed += ApplyLayout(folders.StringAt(i), fSettings.layout) != B_OK ? 1 : 0;
	text.SetToFormat(B_TRANSLATE("Layouts set: %d, failed: %d."),
		(int)(folders.CountStrings() - failed), (int)failed);
	fStatus->SetText(text);
}


bool
MainWindow::_CheckTools(const RipJob& job)
{
	BString missing;
	auto need = [&](const char* command) {
		if (!IsInstalled(command) && missing.FindFirst(command) < 0)
			missing << "\n    " << command;
	};
	// ffmpeg also checks every encoded file
	need("ffmpeg");
	for (const Output& output : job.outputs) {
		if (output.format == FORMAT_MP3)
			need("lame");
		else if (output.format == FORMAT_FLAC || output.format == FORMAT_IMAGE)
			need("flac");
	}
	if (missing.IsEmpty())
		return true;

	BString text(B_TRANSLATE("These tools are needed for this rip but aren't installed:"));
	text << missing;
	BAlert* alert = new BAlert("tools", text, B_TRANSLATE("Cancel"),
		B_TRANSLATE("Open Preferences"));
	alert->SetShortcut(0, B_ESCAPE);
	if (alert->Go() == 1)
		_ShowPreferences();
	return false;
}


// New files are only searchable if their drive already has the indexes.
bool
MainWindow::_CheckIndexes(const RipJob& job)
{
	std::set<dev_t> checked;
	for (const Output& output : job.outputs) {
		entry_ref ref;
		if (BEntry(output.folder.String(), true).GetRef(&ref) != B_OK
			|| !checked.insert(ref.device).second)
			continue;
		char drive[B_FILE_NAME_LENGTH] = "";
		BVolume(ref.device).GetName(drive);

		BString text;
		if (!VolumeSupportsQueries(ref.device)) {
			text.SetToFormat(B_TRANSLATE("The drive \"%s\" can't be indexed, so searches "
				"won't find the new files there."), drive);
			BAlert* alert = new BAlert("indexes", text, B_TRANSLATE("Cancel"),
				B_TRANSLATE("Rip anyway"));
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 0)
				return false;
			continue;
		}

		std::vector<const MusicIndex*> missing = MissingRecommendedIndexes(ref.device);
		bool needed = false;
		BString names;
		for (const MusicIndex* index : missing) {
			needed = needed || index->written;
			if (!index->twin)
				names << "\n    " << index->attribute;
		}
		AttributeStatus attributes;
		const bool columns = CheckAttributes(attributes) == B_OK
			&& (attributes.missing > 0 || attributes.different > 0);
		if (!needed && !columns)
			continue;

		text.SetToFormat(B_TRANSLATE("The drive \"%s\" isn't set up for music yet. Files "
			"ripped now won't turn up in searches or have columns in Tracker until it is."),
			drive);
		if (!names.IsEmpty())
			text << "\n\n" << B_TRANSLATE("Indexes to add:") << names;
		if (columns)
			text << "\n\n" << B_TRANSLATE("The music attributes also need adding to Haiku, "
				"so Tracker can show them as columns.");
		text << "\n\n" << B_TRANSLATE("Music already on the drive also needs "
			"re-indexing, from the Library menu.");
		BAlert* alert = new BAlert("indexes", text, B_TRANSLATE("Cancel"),
			B_TRANSLATE("Rip without"), B_TRANSLATE("Add and rip"));
		alert->SetShortcut(0, B_ESCAPE);
		int32 choice = alert->Go();
		if (choice == 0)
			return false;
		if (choice != 2)
			continue;
		if (columns && RegisterAttributes() != B_OK) {
			(new BAlert("indexes", B_TRANSLATE("The attributes couldn't be added."),
				B_TRANSLATE("OK")))->Go(NULL);
			return false;
		}
		for (const MusicIndex* index : missing) {
			status_t status = AddIndex(ref.device, *index);
			if (status != B_OK) {
				text.SetToFormat(B_TRANSLATE("Couldn't add the index %s: %s"),
					index->attribute, strerror(status));
				(new BAlert("indexes", text, B_TRANSLATE("OK")))->Go(NULL);
				return false;
			}
		}
	}
	return true;
}


void
MainWindow::_StartRip()
{
	if (fRipThread >= 0 || fAlbum.tracks.empty())
		return;
	_ReadFields();

	// Haiku renames tracks once it has looked a disc up, so refresh the paths
	Disc current;
	if (!fRetrying) {
		if (FindDisc(current) != B_OK || current.id != fDisc.id) {
			_Scan();
			return;
		}
		for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
			fAlbum.tracks[i].path = current.info.tracks[i].path;
			fAlbum.tracks[i].startFrame = current.info.tracks[i].startFrame;
		}
	}

	// a careful second go reads just the chosen tracks and replaces their files
	const bool again = !fAgain.empty();
	RipJob job;
	job.album = fAlbum;
	if (again) {
		for (size_t i = 0; i < job.album.tracks.size(); i++)
			job.album.tracks[i].selected = fAgain.count(i) > 0;
	}
	if (fRetrying) {
		job.retry = fRetry;
		for (size_t i = 0; i < job.album.tracks.size(); i++) {
			job.album.tracks[i].selected = false;
			for (const RetryEntry& entry : fRetry)
				job.album.tracks[i].selected = job.album.tracks[i].selected
					|| entry.index == (int32)i;
		}
	}
	job.coverPath = fCoverPath;
	job.device = current.device;
	DriveInfo ripDrive;
	const bool knownDrive = !fRetrying && IdentifyDrive(current.device, ripDrive) == B_OK;
	const BString driveName = knownDrive ? ripDrive.Name() : BString();
	job.directRead = true;
	job.careful = fSettings.carefulRead || again;
	job.warmUp = fSettings.WarmUpFor(driveName);
	job.cueSheet = fSettings.cueSheet;
	job.albumLog = fSettings.albumLog;
	job.extraTags = fSettings.extraTags;
	job.bothNames = fSettings.bothNames;
	job.checkAccurateRip = fSettings.checkAccurateRip && !fRetrying;
	job.checkCTDB = fSettings.checkCTDB && !fRetrying;
	job.repairCTDB = fSettings.repairCTDB && job.checkCTDB;
	job.replace = again || fRetrying;
	if (fRetrying)
		job.cueSheet = false;	// the first rip's is right, and this one has only some tracks
	if ((job.directRead || job.careful) && knownDrive)
		job.readOffset = fSettings.driveOffsets.GetInt32(ripDrive.Name(), 0);
	fRipOffset = job.readOffset;
	job.mp3CoverEdge = fSettings.mp3CoverEdge;
	job.losslessCoverEdge = fSettings.losslessCoverEdge;
	job.saveCover = fSettings.saveCover;
	job.coverName = fSettings.coverName;
	job.coverQuality = fSettings.coverQuality;
	job.coverMaxKB = fSettings.coverMaxKB;
	if (fSettings.applyLayout)
		job.layout = fSettings.layout;
	job.id3v1 = fSettings.id3v1;
	job.discID = fDisc.id;
	if (!fRetrying)
		job.toc = fDisc.offsets;
	job.firstTrack = fDisc.firstTrack;
	job.cddbID = fDisc.cddbID;
	if (knownDrive) {
		job.driveName = BString(ripDrive.Name()) << ", firmware " << ripDrive.firmware;
		if (job.readOffset != 0)
			job.offsetSource = fSettings.offsetSources.GetString(ripDrive.Name(), "");
	}
	for (int32 row = 0; row < kRows; row++) {
		if (fEnabled[row]->Value() != B_CONTROL_ON)
			continue;
		Output output;
		output.format = _RowFormat(row);
		output.folder = fSettings.formats[output.format].folder;
		output.names = fSettings.names;
		if (IsLossy(output.format)) {
			int32 count;
			const Quality* qualities = Qualities(output.format, count);
			int32 chosen = fSettings.quality[output.format];
			output.quality = qualities[chosen >= 0 && chosen < count ? chosen : 0].argument;
		}
		job.outputs.push_back(output);
	}
	// a redo of some tracks, or a retry, has no use for the whole disc
	if (fImage->Value() == B_CONTROL_ON && !again && !fRetrying) {
		Output output;
		output.format = FORMAT_IMAGE;
		output.folder = fSettings.formats[FORMAT_IMAGE].folder;
		output.names = fSettings.names;
		job.outputs.push_back(output);
	}
	if (job.outputs.empty() || !_CheckTools(job) || !_PrepareFolders(job)
		|| (!fScripted && !_CheckIndexes(job)))
		return;
	if (!fScripted && fCreditsPending.count(fAlbum.releaseID) > 0) {
		BAlert* alert = new BAlert("credits",
			B_TRANSLATE("Composer and ISRC details are still loading."),
			B_TRANSLATE("Wait"), B_TRANSLATE("Rip without them"));
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 0)
			return;
	}

	int32 existing = 0;
	int32 foreign = 0;
	for (const Track& track : job.album.tracks) {
		for (const Output& output : job.outputs) {
			BString path = OutputPath(job.album, track, output);
			if (!track.selected || output.format == FORMAT_IMAGE
					|| !BEntry(path.String()).Exists())
				continue;
			existing++;
			// CD Masher marks everything it rips
			attr_info info;
			if (BNode(path.String()).GetAttrInfo("Rip:Tool", &info) != B_OK)
				foreign++;
		}
	}
	if (fRetrying)
		;
	else if (existing > 0 && !again && fScripted)
		job.replace = fScriptReplace;
	else if (existing > 0 && !again) {
		BString text;
		text.SetToFormat(B_TRANSLATE("Files that already exist: %d."), (int)existing);
		if (foreign > 0) {
			BString note;
			note.SetToFormat(B_TRANSLATE("\n\n%d of them weren't ripped by CD Masher."),
				(int)foreign);
			text << note;
		}
		BAlert* alert = new BAlert("exists", text, B_TRANSLATE("Cancel"),
			B_TRANSLATE("Replace"), B_TRANSLATE("Skip them"));
		alert->SetShortcut(0, B_ESCAPE);
		int32 choice = alert->Go();
		if (choice == 0)
			return;
		job.replace = choice == 1;
	}

	if (!fAlbum.releaseID.IsEmpty())
		fSettings.SetChosenRelease(fDisc.id, fAlbum.releaseID);
	for (const Output& output : job.outputs)
		fSettings.formats[output.format].volume = VolumeName(output.folder);
	_SaveSettings();

	// claimed last, after every question; the rip thread releases it
	if (!fRetrying && !ClaimDrive()) {
		(new BAlert("busy", B_TRANSLATE("The drive offset check is still reading the disc. "
			"Try again in a moment."), B_TRANSLATE("OK")))->Go(NULL);
		return;
	}

	fRipped.clear();
	for (size_t i = 0; i < job.album.tracks.size(); i++) {
		if (job.album.tracks[i].selected)
			fRipped.push_back(i);
	}

	fCancel = false;
	fRipScripted = fScripted;
	if (fRetrying) {
		// the tracks that were fine keep their status
		for (const RetryEntry& entry : fRetry) {
			fStatuses[entry.index] = "";
			_UpdateRow(entry.index);
		}
	} else {
		fStatuses.assign(fAlbum.tracks.size(), "");
		for (size_t i = 0; i < fAlbum.tracks.size(); i++)
			_UpdateRow(i);
	}
	fProgress->SetTo(0);

	RipRequest* request = new RipRequest{ job, BMessenger(this), &fCancel, !fRetrying };
	fRipStarted = system_time();
	fRipTime = 0;
	fStage = "";
	fStageTrack = -1;
	fReadSpeed = 0;
	fEncodeSpeed = 0;
	fEncodeFormat = -1;
	if (!fRetrying) {
		fArState = fCtdbState = 0;
		fVerified = fChecked = 0;
		fArVerified = fArTotal = fArLowest = 0;
	}
	fReadingNow = 0;
	fLatestEncode = 0;
	fLatestFormat = -1;
	fActiveEncoders = 0;
	_ShowStats();
	BMessage tick(kMsgClock);
	delete fClock;
	fClock = new BMessageRunner(BMessenger(this), &tick, 1000000);

	if (again) {
		fCareful->SetValue(B_CONTROL_ON);
		fCarefulForNow = true;
	}
	_ForgetDone();
	fRipCareful = job.careful;
	fReadShare.assign(job.album.tracks.size(), 0);
	fCheckShare.assign(job.album.tracks.size(), 0);
	fAnimation->Start();
	fRipThread = spawn_thread(RipThread, "ripper: disc reader", B_NORMAL_PRIORITY, request);
	resume_thread(fRipThread);
	_UpdateControls();
}


void
MainWindow::_RipFinished(BMessage* message)
{
	fRipThread = -1;
	if (fCarefulForNow) {
		fCareful->SetValue(fSettings.carefulRead);
		fCarefulForNow = false;
	}

	delete fClock;
	fClock = NULL;
	fRipTime = message->GetInt64("elapsed", 0);
	fReadSpeed = message->GetDouble("read speed", 0);
	fEncodeSpeed = message->GetDouble("encode speed", 0);
	fEncodeFormat = message->GetInt32("encode format", -1);
	const bool retried = fRetrying;
	fRetrying = false;
	if (!retried) {
		fArState = message->GetInt32("ar state", 0);
		fArVerified = message->GetInt32("ar verified", 0);
		fArTotal = message->GetInt32("ar total", 0);
		fArLowest = message->GetInt32("ar lowest", 0);
		fCtdbVerified = message->GetInt32("ctdb verified", 0);
		fCtdbState = message->GetInt32("ctdb state", 0);
		fVerified = message->GetInt32("verified", 0);
		fChecked = message->GetInt32("checked", 0);
		fCtdbTotal = message->GetInt32("ctdb total", 0);
		fRepairedTracks = message->GetInt32("repaired tracks", 0);
	}
	_ShowStats();
	// kept for Retry failed encodes; a retry that fails again brings its own
	fRetry.clear();
	BMessage kept;
	for (int32 i = 0; message->FindMessage("retry", i, &kept) == B_OK; i++) {
		RetryEntry entry;
		entry.index = kept.GetInt32("track", 0);
		entry.format = (Format)kept.GetInt32("format", 0);
		entry.wav = kept.GetString("wav", "");
		entry.length = kept.GetInt64("length", 0);
		entry.hash = (uint64)kept.GetInt64("hash", 0);
		entry.method = kept.GetString("method", "");
		entry.crc = kept.GetInt64("crc", -1);
		entry.arConfidence = kept.GetInt32("ar", -1);
		entry.ctdbConfidence = kept.GetInt32("ctdb", -1);
		entry.arMismatch = kept.GetBool("armm", false);
		entry.uncertain = kept.GetBool("uncertain", false);
		fRetry.push_back(entry);
	}
	fRetryDisc = fDisc.id;

	int32 failed = message->GetInt32("failed", 0);
	bool canceled = message->GetBool("canceled", false);
	BString summary;
	summary.SetToFormat(B_TRANSLATE("Files saved: %d, failed: %d, skipped: %d."),
		(int)message->GetInt32("ok", 0), (int)failed, (int)message->GetInt32("skipped", 0));
	int32 uncertain = message->GetInt32("uncertain", 0);
	if (uncertain > 0) {
		BString count;
		count.SetToFormat(B_TRANSLATE("Uncertain tracks: %d."), (int)uncertain);
		summary << " " << count;
	}
	if (canceled)
		summary.Prepend(BString(B_TRANSLATE("Stopped.")) << " ");
	// say plainly how it ended
	bool succeeded = !canceled && failed == 0;
	BString outcome;
	if (canceled)
		outcome = "";		// the summary already begins with "Stopped."
	else if (failed > 0 || uncertain > 0)
		outcome = B_TRANSLATE("Finished with problems.");
	else
		outcome = BString("✔ ") << B_TRANSLATE("Done.");
	if (!outcome.IsEmpty())
		summary.Prepend(outcome << " ");
	fStatus->SetFont(be_bold_font);
	fStatus->SetText(summary);
	fLastRipDisc = fDisc.id;
	fLastRip.SetToFormat("%s saved=%d failed=%d skipped=%d uncertain=%d accuraterip=%d/%d "
		"ctdb=%d/%d repaired=%d seconds=%d retryable=%d image=%s", canceled ? "stopped" : failed > 0 || uncertain > 0 ? "problems" : "done",
		(int)message->GetInt32("ok", 0), (int)failed, (int)message->GetInt32("skipped", 0),
		(int)uncertain, (int)fArVerified, (int)fArTotal, (int)fCtdbVerified, (int)fCtdbTotal, (int)fRepairedTracks,
		(int)(fRipTime / 1000000), (int)fRetry.size(),
		message->HasString("image") ? "yes" : "no");
	if (succeeded)
		fProgress->SetTo(1);
	fRipDone = succeeded;
	if (canceled) {
		// tracks that were still in progress say nothing; finished ones keep their word
		const BString finished[] = { B_TRANSLATE("Done"), B_TRANSLATE("Failed"),
			B_TRANSLATE("Uncertain"), B_TRANSLATE("Skipped"), B_TRANSLATE("AccurateRip ✔"),
			B_TRANSLATE("AccurateRip: Mismatch") };
		for (size_t i = 0; i < fStatuses.size(); i++) {
			bool keep = false;
			for (const BString& word : finished)
				keep = keep || fStatuses[i] == word;
			if (!keep && !fStatuses[i].IsEmpty()) {
				fStatuses[i] = "";
				_UpdateRow((int32)i);
			}
		}
	}
	_UpdateControls();
	_AnimateEnd(message, canceled);

	if (!canceled) {
		BNotification notification(failed > 0 || uncertain > 0
			? B_ERROR_NOTIFICATION : B_INFORMATION_NOTIFICATION);
		notification.SetGroup("CD Masher");
		notification.SetTitle(fAlbum.title);
		notification.SetContent(summary);
		notification.Send();
	}

	std::set<int32> troubled;
	int32 index;
	for (int32 i = 0; message->FindInt32("troubled", i, &index) == B_OK; i++)
		troubled.insert(index);
	// stopping doesn't undo the trouble already met
	const bool offer = !troubled.empty();
	// only when every file passed, so a disc worth retrying stays in the drive
	const bool eject = !retried && succeeded && uncertain == 0 && message->GetInt32("ok", 0) > 0
		&& fSettings.ejectWhenDone;
	if (eject && !offer)
		_EjectAfterRip(summary);

	if (fRipScripted) {
		fRipScripted = false;
		return;
	}
	BString report(message->GetString("report", ""));
	const bool canRetry = !fRetry.empty();
	if (canRetry) {
		report << B_TRANSLATE("The audio was kept, so the disc isn't read again. Fix the "
			"problem, then retry the failed encodes.") << "\n";
	}
	if (report.IsEmpty() && !offer)
		return;
	BString text(summary);
	text << "\n\n" << report;
	BString mismatched;
	int32 mismatch;
	for (int32 i = 0; message->FindInt32("ar mismatch", i, &mismatch) == B_OK; i++) {
		if (!mismatched.IsEmpty())
			mismatched << ", ";
		mismatched << mismatch;
	}
	if (!mismatched.IsEmpty()) {
		BString line;
		line.SetToFormat(B_TRANSLATE("AccurateRip didn't match track(s) %s, so they may "
			"not have been read accurately."), mismatched.String());
		text << line << "\n";
	}
	if (!offer && canRetry) {
		BAlert* alert = new BAlert("report", text, B_TRANSLATE("OK"),
			B_TRANSLATE("Retry failed encodes"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 1)
			PostMessage(kMsgRetryEncodes);
		return;
	}
	if (!offer) {
		(new BAlert("report", text, B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go(NULL);
		return;
	}

	text << "\n" << B_TRANSLATE("Reading had trouble. Careful reading checks the audio, but "
		"takes much longer. It replaces the files of the tracks it reads.");
	BString those;
	those.SetToFormat(B_TRANSLATE("Redo problem tracks (%d)"), (int)troubled.size());
	// after Stop, redoing the whole rip would carry on with what was stopped
	// with encodes to retry as well, the third choice is retrying them, not redoing it all
	BAlert* alert = canceled || canRetry
		? new BAlert("careful", text, B_TRANSLATE("Not now"),
			canRetry ? B_TRANSLATE("Retry failed encodes") : those.String(),
			canRetry ? those.String() : NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT)
		: new BAlert("careful", text, B_TRANSLATE("Not now"),
			B_TRANSLATE("Redo whole rip"), those.String(), B_WIDTH_AS_USUAL,
			B_OFFSET_SPACING, B_WARNING_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	int32 choice = alert->Go();
	if (choice == 0) {
		if (eject)
			_EjectAfterRip(summary);
		return;
	}
	if (canRetry && choice == 1) {
		PostMessage(kMsgRetryEncodes);
		return;
	}
	if (!canceled && !canRetry && choice == 1)
		fAgain.insert(fRipped.begin(), fRipped.end());
	else
		fAgain = troubled;
	PostMessage(kMsgRipAgain);
}


// Live figures while ripping; the total time and the records once it's over.
void
MainWindow::_ShowStats()
{
	if (fRipStarted == 0) {
		fStats->SetText("");
		return;
	}

	bool live = fRipThread >= 0;
	int32 seconds = fRipTime / 1000000;
	BString text;
	text.SetToFormat(live ? B_TRANSLATE("Elapsed: %d:%02d")
		: B_TRANSLATE("Last rip: total time %d:%02d"), (int)(seconds / 60),
		(int)(seconds % 60));
	if (live && !fStage.IsEmpty()) {
		// how long this stage has taken, so a slow spot shows
		int32 spent = (system_time() - fStageStart) / 1000000;
		BString stage;
		stage.SetToFormat("%s %d:%02d", fStage.String(), (int)(spent / 60),
			(int)(spent % 60));
		text << " · " << stage;
	}

	// 1x is the speed an audio CD plays at
	double read = live ? fReadingNow : fReadSpeed;
	BString part;
	if (read > 0) {
		part.SetToFormat(live ? B_TRANSLATE("Reading: %.1f MiB/s (%.1f×)")
			: B_TRANSLATE("Max read: %.1f MiB/s (%.1f×)"), read / (1024 * 1024),
			read / (44100 * 4));
		text << " · " << part;
	}
	if (live) {
		part.SetToFormat(B_TRANSLATE("Encoders running: %d"), (int)fActiveEncoders);
		text << " · " << part;
		if (fLatestEncode > 0) {
			part.SetToFormat(B_TRANSLATE("Last encode: %.0f× (%s)"), fLatestEncode,
				FormatName((Format)fLatestFormat));
			text << " · " << part;
		}
	} else if (fEncodeSpeed > 0) {
		part.SetToFormat(B_TRANSLATE("Max encode: %.0f× playback (%s)"), fEncodeSpeed,
			FormatName((Format)fEncodeFormat));
		text << " · " << part;
	}
	BString tip(text);
	if (!live && (fArState != 0 || fCtdbState == 3)) {
		const bool both = fArState == 3 && fCtdbState == 3;
		if (fArState == 0) {
			part.SetToFormat(B_TRANSLATE("CTDB: %d of %d"), (int)fCtdbVerified,
				(int)fCtdbTotal);
		} else if (both) {
			part.SetToFormat(B_TRANSLATE("Verified: %d of %d (AccurateRip %d, CTDB %d)"),
				(int)fVerified, (int)fChecked, (int)fArVerified, (int)fCtdbVerified);
		} else if (fArState == 1)
			part = B_TRANSLATE("AccurateRip: disc not in database");
		else if (fArState == 2)
			part = B_TRANSLATE("AccurateRip: Lookup failed");
		else
			part.SetToFormat(B_TRANSLATE("AccurateRip: %d of %d"), (int)fArVerified,
				(int)fArTotal);
		if (!both && fArState != 0 && fArState != 3 && fCtdbState == 3) {
			// AccurateRip couldn't help, so say what CTDB made of it
			BString second;
			second.SetToFormat(B_TRANSLATE("CTDB: %d of %d"), (int)fCtdbVerified,
				(int)fCtdbTotal);
			part << " · " << second;
		}
		if (fRepairedTracks > 0) {
			BString repaired;
			repaired.SetToFormat(B_TRANSLATE("repaired %d"), (int)fRepairedTracks);
			part << " · " << repaired;
		}
		text << " · " << part;
		tip << " · " << part;
		if (fArState == 3 && fArVerified > 0) {
			part.SetToFormat(B_TRANSLATE(" (lowest confidence %d)"), (int)fArLowest);
			tip << part;
		}
	}
	fStats->SetText(text);
	fStats->SetToolTip(tip.String());
}


void
MainWindow::_EjectAfterRip(const BString& outcome)
{
	fEjectedOutcome = outcome;
	EjectRequest* request = new EjectRequest{ fDisc, BMessenger(this) };
	StartThread(EjectThread, "eject disc", request);
}


// Something changed, so the finished rip no longer describes what Rip would do.
// The chosen tracks' audio up to each one, as a share of all of it; the last
// entry is the whole. weights says how much of each track counts.
static float
ShareOfRip(const std::vector<Track>& tracks, const std::vector<int32>& ripped,
	const std::vector<float>& weights)
{
	double done = 0;
	double total = 0;
	for (int32 index : ripped) {
		total += tracks[index].frames;
		done += tracks[index].frames * weights[index];
	}
	return total > 0 ? done / total : 0;
}


void
MainWindow::_AnimateRip(const BMessage* message)
{
	if (fRipThread < 0 || fReadShare.size() != fAlbum.tracks.size())
		return;
	const int32 reading = message->GetInt32("reading index", -1);
	const bool allRead = message->GetBool("reading done", false);
	bool checking = false;
	// tracks are read in order, so any before this one are finished with
	for (int32 index : fRipped) {
		if (allRead || (reading >= 0 && index < reading)) {
			fReadShare[index] = 1;
			fCheckShare[index] = fRipCareful ? 1 : 0;
		}
	}
	if (reading >= 0 && reading < (int32)fReadShare.size()) {
		const float part = message->GetFloat("read part", 0);
		float read = part;
		if (fRipCareful) {
			// paranoia's pass fills the track, then comparing follows over it
			read = std::min(1.0f, part / kParanoiaShare);
			const float checked = std::max(0.0f,
				(part - kParanoiaShare) / (1 - kParanoiaShare));
			checking = part >= kParanoiaShare - 0.001f;
			fCheckShare[reading] = std::max(fCheckShare[reading], checked);
		}
		fReadShare[reading] = std::max(fReadShare[reading], read);
	}
	const float read = ShareOfRip(fAlbum.tracks, fRipped, fReadShare);
	const float checked = ShareOfRip(fAlbum.tracks, fRipped, fCheckShare);
	if (reading < 0) {
		fAnimation->SetEncoding(read, checked);
		return;
	}
	// checking the position takes a while without moving on
	fAnimation->SetReading(read, checked, checking,
		fStage != B_TRANSLATE_CONTEXT("Checking position", "Ripper"));
}


void
MainWindow::_AnimateEnd(const BMessage* message, bool canceled)
{
	if (canceled) {
		fAnimation->Reset();
		return;
	}
	std::set<int32> problems;
	int32 index;
	for (int32 i = 0; message->FindInt32("problem", i, &index) == B_OK; i++)
		problems.insert(index);
	if (message->GetInt32("failed", 0) > 0 || !problems.empty()) {
		std::vector<float> places;
		double total = 0;
		for (int32 ripped : fRipped)
			total += fAlbum.tracks[ripped].frames;
		double before = 0;
		for (int32 ripped : fRipped) {
			if (problems.count(ripped) > 0 && total > 0)
				places.push_back((before + fAlbum.tracks[ripped].frames / 2.0) / total);
			before += fAlbum.tracks[ripped].frames;
		}
		fAnimation->Fail(places);
		return;
	}

	// one format's files are listed: the lossless one's, if any were saved
	std::vector<BString> paths;
	for (bool lossy : { false, true }) {
		BString path;
		for (int32 i = 0; message->FindString("saved", i, &path) == B_OK; i++) {
			if (IsLossy((Format)message->GetInt32("saved format", i, 0)) == lossy)
				paths.push_back(path);
		}
		if (!paths.empty())
			break;
	}
	entry_ref folder;
	std::vector<BString> names;
	if (!paths.empty()) {
		BPath parent;
		BPath(paths[0].String()).GetParent(&parent);
		if (get_ref_for_path(parent.Path(), &folder) == B_OK) {
			for (const BString& path : paths)
				names.push_back(BPath(path.String()).Leaf());
		}
	}
	if (names.empty())
		fAnimation->Reset();	// every file was already there
	else {
		fAnimation->SetMismatch(message->HasInt32("ar mismatch"));
		fAnimation->Finish(folder, names);
	}
}


// Saved Tracker queries about how the music was ripped. Each only finds files on
// volumes that have the index, and only files ripped by a version that writes it.
void
MainWindow::_BuildQueriesMenu(BMenuBar* menuBar)
{
	BMenu* queries = new BMenu(B_TRANSLATE("Queries"));
	auto add = [&](BMenu* menu, const char* label, const BString& predicate, int32 days = 0) {
		BMessage* message = new BMessage(kMsgQuery);
		message->AddString("label", label);
		message->AddString("predicate", predicate);
		if (days > 0)
			message->AddInt32("days", days);
		menu->AddItem(new BMenuItem(label, message));
	};
	add(queries, B_TRANSLATE("Uncertain rips"), "Rip:Check==\"Uncertain\"");
	queries->AddSeparatorItem();
	add(queries, B_TRANSLATE("Verified by AccurateRip"), "Rip:AccurateRip==\"Verified\"");
	add(queries, B_TRANSLATE("Didn't match AccurateRip"), "Rip:AccurateRip==\"Mismatch\"");
	add(queries, B_TRANSLATE("Verified by CTDB"), "Rip:CTDB==\"Verified\"");
	queries->AddSeparatorItem();
	add(queries, B_TRANSLATE("Read carefully"), "Rip:Method==\"Careful\"");
	queries->AddSeparatorItem();
	add(queries, B_TRANSLATE("Ripped in the last 7 days"), "x", 7);
	add(queries, B_TRANSLATE("Ripped in the last 30 days"), "x", 30);

	// every drive attached now, and every one with an offset saved
	std::set<BString> drives;
	for (const DriveInfo& drive : FindOpticalDrives())
		drives.insert(drive.Name());
	char* name;
	type_code type;
	for (int32 i = 0; fSettings.driveOffsets.GetInfo(B_INT32_TYPE, i, &name, &type) == B_OK; i++)
		drives.insert(BString(name));
	if (!drives.empty()) {
		queries->AddSeparatorItem();
		BMenu* with = new BMenu(B_TRANSLATE("Ripped with"));
		for (const BString& drive : drives) {
			BString quoted(drive);
			quoted.RemoveAll("\"");
			BString predicate("Rip:Drive==\"");
			predicate << quoted << "\"";
			add(with, drive.String(), predicate);
		}
		queries->AddItem(with);
	}

	BMenuItem* library = menuBar->FindItem(B_TRANSLATE("Library"));
	if (library != NULL && library->Submenu() != NULL) {
		library->Submenu()->AddSeparatorItem();
		library->Submenu()->AddItem(queries);
		library->Submenu()->AddItem(new BMenuItem(B_TRANSLATE("Show Rip Logs"),
			new BMessage(kMsgShowLogs)));
	}
}


// every format's folder, whether or not that format is being saved just now
std::vector<BString>
MainWindow::_MusicFolders() const
{
	std::vector<BString> folders;
	std::set<BString> seen;
	for (const FormatSettings& format : fSettings.formats) {
		if (!format.folder.IsEmpty() && BEntry(format.folder.String()).Exists()
			&& seen.insert(format.folder).second)
			folders.push_back(format.folder);
	}
	return folders;
}


void
MainWindow::_ForgetDone()
{
	fRipDone = false;
	if (fRipThread < 0)
		fAnimation->Reset();
	fStatus->SetFont(be_plain_font);
	_UpdateControls();
}


struct UpdateRequest {
	BMessenger	target;
	bool		manual;
};


static int32
UpdateThread(void* data)
{
	UpdateRequest* request = static_cast<UpdateRequest*>(data);
	BString tag, url;
	bool newer = false;
	status_t status = CheckForUpdate(tag, url, newer);
	BMessage result(kMsgUpdateResult);
	result.AddInt32("status", status);
	result.AddBool("newer", newer);
	result.AddBool("manual", request->manual);
	result.AddString("tag", tag);
	result.AddString("url", url);
	request->target.SendMessage(&result);
	delete request;
	return 0;
}


void
MainWindow::_StartUpdateCheck(bool manual)
{
	if (fCheckingUpdate)
		return;
	fCheckingUpdate = true;
	UpdateRequest* request = new UpdateRequest{ BMessenger(this), manual };
	StartThread(UpdateThread, "update check", request);
}


// A new release is announced once, by a notification that opens its page when clicked; asking
// from the App menu always answers.
void
MainWindow::_UpdateChecked(BMessage* message)
{
	fCheckingUpdate = false;
	const bool manual = message->GetBool("manual", false);
	const bool newer = message->GetBool("newer", false);
	BString tag(message->GetString("tag", ""));
	BString url(message->GetString("url", ""));
	if (message->GetInt32("status", B_ERROR) != B_OK) {
		if (manual) {
			(new BAlert("update", B_TRANSLATE("Couldn't reach GitHub to look for a newer "
				"version."), B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
				B_WARNING_ALERT))->Go(NULL);
		}
		return;
	}
	fSettings.lastUpdateCheck = time(NULL);
	if (!newer) {
		_SaveSettings();
		if (manual) {
			BString text;
			text.SetToFormat(B_TRANSLATE("CD Masher %s is the newest version."),
				CDMASHER_VERSION);
			(new BAlert("update", text, B_TRANSLATE("OK")))->Go(NULL);
		}
		return;
	}

	if (manual) {
		BString text;
		text.SetToFormat(B_TRANSLATE("A newer version is out: %s. You have %s."), tag.String(),
			CDMASHER_VERSION);
		BAlert* alert = new BAlert("update", text, B_TRANSLATE("Not now"),
			B_TRANSLATE("Open the download page"));
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 1) {
			BUrl page(url.String(), false);
			page.OpenWithPreferredApplication();
		}
	} else if (fSettings.notifiedUpdate != tag) {
		BNotification notification(B_INFORMATION_NOTIFICATION);
		notification.SetGroup("CD Masher");
		notification.SetTitle(B_TRANSLATE("A new version of CD Masher is out"));
		BString text;
		text.SetToFormat(B_TRANSLATE("%s is available. Click to open the download page."),
			tag.String());
		notification.SetContent(text);
		notification.SetOnClickApp("application/x-vnd.Be.URL.https");
		notification.AddOnClickArg(url);
		notification.Send();
	}
	fSettings.notifiedUpdate = tag;
	_SaveSettings();
}


void
MainWindow::_SaveSettings()
{
	// only the chosen format in each group is ever on
	for (FormatSettings& format : fSettings.formats)
		format.enabled = false;
	for (int32 row = 0; row < kRows; row++)
		fSettings.formats[_RowFormat(row)].enabled = fEnabled[row]->Value() == B_CONTROL_ON;
	fSettings.formats[FORMAT_IMAGE].enabled = fImage->Value() == B_CONTROL_ON;
	BMenuItem* marked = fQuality->Menu()->FindMarked();
	if (marked != NULL)
		fSettings.quality[fSettings.lossyFormat] = fQuality->Menu()->IndexOf(marked);
	fSettings.ejectWhenDone = fEject->Value() == B_CONTROL_ON;
	fSettings.ripWhenInserted = fAutoRip->Value() == B_CONTROL_ON;
	if (!fCarefulForNow)
		fSettings.carefulRead = fCareful->Value() == B_CONTROL_ON;
	_SendPreferences();
	fSettings.columns.MakeEmpty();
	fTracks->SaveState(&fSettings.columns);
	fSettings.Save();
}
