#include "MainWindow.h"

#include <AboutWindow.h>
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
#include "TagCheck.h"
#include "TagSyncWindow.h"
#include "DriveInfo.h"
#include "CoverWindow.h"
#include "Layout.h"
#include "LibraryWindow.h"
#include "Setup.h"
#include "PreferencesWindow.h"
#include "Lookup.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


enum {
	kMsgScan = 'scan',
	kMsgDiscFound = 'dscF',
	kMsgReleases = 'rels',
	kMsgCoverReady = 'cvrR',
	kMsgCredits = 'crdt',
	kMsgCoverSizes = 'cvSz',
	kMsgLibrary = 'lbry',
	kMsgPreferences = 'stup',
	kMsgFirstRun = 'frst',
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
	kMsgRipClicked = 'rClk',
	kMsgOutputChanged = 'outC',
	kMsgFormat = 'fmtC',
	kMsgSource = 'srcP',
	kMsgLookupDone = 'lkDn',
	kMsgCountdown = 'cntD',
	kMsgEjectDisc = 'ejDs',
	kMsgOtherMatches = 'oMat',
	kMsgFolderChosen = 'fldC',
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
	{ B_TRANSLATE_MARK("V0: best, variable, about 245 kbps"), "-V 0" },
	{ B_TRANSLATE_MARK("320 kbps: constant, largest files"), "-b 320" },
	{ B_TRANSLATE_MARK("V2: high, variable, about 190 kbps"), "-V 2" },
	{ B_TRANSLATE_MARK("V4: smaller, variable, about 165 kbps"), "-V 4" }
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
static const off_t kRates[FORMAT_COUNT] = { 40000, 125000, 125000, 34000, 34000, 26000 };

// the pause before a newly inserted disc rips itself
static const int32 kAutoRipSeconds = 10;
// and how much longer it may wait for composers or a cover
static const int32 kAutoRipPatience = 60;

static const Format kLossyFormats[] = { FORMAT_MP3, FORMAT_AAC, FORMAT_VORBIS, FORMAT_OPUS };
static const Format kLosslessFormats[] = { FORMAT_FLAC, FORMAT_ALAC };


static const int32 kCoverEdges[] = { 0, 1200, 1000, 600, -1 };
static const char* kCoverLabels[] = { B_TRANSLATE_MARK("Original size"), "1200 px", "1000 px",
	"600 px", B_TRANSLATE_MARK("Don't embed") };


static BMenuField*
CoverSizeField(const char* name, const char* label, int32 chosen)
{
	BPopUpMenu* menu = new BPopUpMenu(name);
	for (const char* size : kCoverLabels) {
		BMenuItem* item = new BMenuItem(B_TRANSLATE_NOCOLLECT(size),
			new BMessage(kMsgOutputChanged));
		item->SetMarked(kCoverEdges[menu->CountItems()] == chosen);
		menu->AddItem(item);
	}
	BMenuField* field = new BMenuField(name, label, menu);
	field->MenuBar()->SetExplicitMinSize(BSize(be_plain_font->Size() * 17, B_SIZE_UNSET));
	return field;
}


static int32
ChosenEdge(BMenuField* field, int32 fallback)
{
	BMenuItem* item = field->Menu()->FindMarked();
	return item != NULL ? kCoverEdges[field->Menu()->IndexOf(item)] : fallback;
}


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
static int32
ScanThread(void* data)
{
	ScanRequest* request = static_cast<ScanRequest*>(data);

	Disc* disc = new Disc;
	status_t status = FindDisc(*disc);
	// only as the app opens, so a disc unmounted on purpose stays that way
	if (status == B_ENTRY_NOT_FOUND && request->generation == 1 && MountAudioCD())
		status = FindDisc(*disc);
	Disc copy = *disc;

	BMessage found(kMsgDiscFound);
	found.AddInt32("generation", request->generation);
	found.AddInt32("status", status);
	found.AddPointer("disc", disc);
	if (request->target.SendMessage(&found) != B_OK)
		delete disc;

	if (status == B_OK) {
		// a barcode on the disc helps tell its releases apart
		copy.barcode = ReadDiscBarcode(copy);
		// the disc's own text first, as it needs no network
		std::vector<Album>* matches = new std::vector<Album>;
		status_t result = ReadCDText(copy, *matches);
		SendMatches(*request, kMsgOtherMatches, SOURCE_CDTEXT, result, matches);

		matches = new std::vector<Album>;
		result = LookUpReleases(copy, *matches);
		SendMatches(*request, kMsgReleases, SOURCE_MUSICBRAINZ, result, matches);

		if (!request->gnudbEmail.IsEmpty()) {
			matches = new std::vector<Album>;
			result = LookUpGnudb(copy, request->gnudbEmail, *matches);
			SendMatches(*request, kMsgOtherMatches, SOURCE_GNUDB, result, matches);
		}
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


struct SizeRequest {
	BMessenger	target;
	BString		path;
};


static int32
SizeThread(void* data)
{
	SizeRequest* request = static_cast<SizeRequest*>(data);
	BMessage message(kMsgCoverSizes);
	message.AddString("path", request->path);
	for (int32 edge : kCoverEdges)
		message.AddInt64("size", edge < 0 ? -1 : EmbeddedCoverSize(request->path, edge));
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
};


static int32
RipThread(void* data)
{
	RipRequest* request = static_cast<RipRequest*>(data);
	RunRipJob(request->job, request->target, *request->cancel);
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
	fEdited(false),
	fScanGeneration(0),
	fCover(-1),
	fCoverPinned(false),
	fCoverLoading(false),
	fRipThread(-1),
	fCancel(false),
	fTagCheckThread(-1),
	fTagCheckCancel(false),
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
	fSettings.Load();
	PruneRipLogs();
	_BuildLayout();
	_UpdateFolders();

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
	fVolumes.StartWatching(this);
	_Scan();

	_StartTagCheck();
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
}


void
MainWindow::_BuildLayout()
{
	BMenuBar* menuBar = new BMenuBar("menu");
	BLayoutBuilder::Menu<>(menuBar)
		.AddMenu(B_TRANSLATE("App"))
			.AddItem(B_TRANSLATE("About CD Masher"), B_ABOUT_REQUESTED)
			.AddItem(B_TRANSLATE("Preferences" B_UTF8_ELLIPSIS), kMsgPreferences, ',')
			.AddSeparator()
			.AddItem(B_TRANSLATE("Quit"), B_QUIT_REQUESTED, 'Q')
		.End()
		.AddMenu(B_TRANSLATE("Disc"))
			.AddItem(B_TRANSLATE("Look up Album again"), kMsgScan, 'R')
			.AddItem(B_TRANSLATE("Eject disc"), kMsgEjectDisc, 'E')
			.AddItem(B_TRANSLATE("Show Rip Logs"), kMsgShowLogs)
		.End();

	BLayoutBuilder::Menu<>(menuBar)
		.AddMenu(B_TRANSLATE("Library"))
			.AddItem(B_TRANSLATE("Indexes and attributes" B_UTF8_ELLIPSIS), kMsgLibrary)
			.AddItem(B_TRANSLATE("Apply music column layout" B_UTF8_ELLIPSIS),
				kMsgApplyLayout)
			.AddItem(B_TRANSLATE("Update tags from attributes" B_UTF8_ELLIPSIS),
				kMsgOpenTagSync)
		.End();

	_BuildQueriesMenu(menuBar);

	fArtist = Field("album artist", B_TRANSLATE("Album artist:"), kMsgEdited);
	fTitle = Field("album", B_TRANSLATE("Album:"), kMsgEdited);
	fYear = Field("year", B_TRANSLATE("Year:"), kMsgEdited);
	fReleased = Field("released", B_TRANSLATE("This release:"), kMsgEdited);
	fGenre = Field("genre", B_TRANSLATE("Genre:"), kMsgEdited);
	fDiscNumber = Field("disc", B_TRANSLATE("Disc:"), kMsgEdited);
	fDiscCount = Field("disc count", B_TRANSLATE("of:"), kMsgEdited);
	fTitle->TextView()->SetExplicitMinSize(BSize(be_plain_font->Size() * 32, B_SIZE_UNSET));
	fCompilation = new BCheckBox("compilation", B_TRANSLATE("Compilation"),
		new BMessage(kMsgEdited));
	BPopUpMenu* sources = new BPopUpMenu("source");
	for (int32 source = 0; source < SOURCE_COUNT; source++) {
		BMessage* message = new BMessage(kMsgSource);
		message->AddInt32("source", source);
		sources->AddItem(new BMenuItem(SourceName(source), message));
	}
	fSourceMenu = new BMenuField("source", B_TRANSLATE("Source:"), sources);
	fSourceMenu->MenuBar()->SetExplicitMinSize(BSize(be_plain_font->Size() * 13,
		B_SIZE_UNSET));
	fSourceMenu->MenuBar()->SetExplicitMaxSize(BSize(be_plain_font->Size() * 17,
		B_SIZE_UNSET));
	fMatchLabel = Label("match", B_TRUNCATE_END);
	fReleaseLabel = Label("release", B_TRUNCATE_END);
	fEjectButton = new BButton("eject disc", B_TRANSLATE("⏏ Eject"),
		new BMessage(kMsgEjectDisc));
	fEjectButton->SetToolTip(B_TRANSLATE("Eject the disc"));
	fPreviousMatch = ArrowButton("previous match", "◀", kMsgPreviousMatch);
	fNextMatch = ArrowButton("next match", "▶", kMsgNextMatch);

	fCoverView = new CoverView();
	fCoverView->SetToolTip(B_TRANSLATE("Click to view the cover at full size, or drop an "
		"image file here to use it"));
	fCoverInfo = Label("cover info", B_TRUNCATE_END);
	fCoverInfo->SetAlignment(B_ALIGN_CENTER);
	fCoverInfo->SetExplicitMinSize(BSize(be_plain_font->Size() * 23, B_SIZE_UNSET));
	fMP3CoverSize = CoverSizeField("mp3 cover size", B_TRANSLATE("Lossy cover:"),
		fSettings.mp3CoverEdge);
	fMP3CoverSize->SetToolTip(B_TRANSLATE("Size of the cover stored inside each lossy file.\n"
		"600 px keeps files small and suits older players."));
	fLosslessCoverSize = CoverSizeField("lossless cover size",
		B_TRANSLATE("Lossless cover:"), fSettings.losslessCoverEdge);
	fLosslessCoverSize->SetToolTip(B_TRANSLATE("Size of the cover stored inside each "
		"lossless file.\n1200 px looks sharp; the original suits an archive."));
	fSaveCover = new BCheckBox("save cover", B_TRANSLATE("Save original in album folder"),
		new BMessage(kMsgOutputChanged));
	fSaveCover->SetValue(fSettings.saveCover);

	fPreviousCover = ArrowButton("previous cover", "◀", kMsgPreviousCover);
	fNextCover = ArrowButton("next cover", "▶", kMsgNextCover);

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
	fTracks->AddColumn(new BStringColumn(B_TRANSLATE("Status"), em * 7, em * 5, em * 20,
		B_TRUNCATE_END), kColumnStatus);
	BStringColumn* isrc = new BStringColumn("ISRC", em * 10, em * 6, em * 14, B_TRUNCATE_END);
	fTracks->AddColumn(isrc, kColumnISRC);
	// right-clicking a column title shows or hides columns
	fTracks->SetColumnVisible(isrc, false);
	if (!fSettings.columns.IsEmpty())
		fTracks->LoadState(&fSettings.columns);
	fTracks->SetSortingEnabled(false);
	fTracks->SetSelectionMode(B_SINGLE_SELECTION_LIST);
	fTracks->SetSelectionMessage(new BMessage(kMsgTrackSelected));
	fTracks->SetInvocationMessage(new BMessage(kMsgToggleTrack));
	fTracks->SetExplicitMinSize(BSize(em * 56, em * 12));

	fTrackTitle = Field("track title", B_TRANSLATE("Track title:"), kMsgTrackEdited);
	fTrackArtist = Field("track artist", B_TRANSLATE("Track artist:"), kMsgTrackEdited);
	fTrackComposer = Field("track composer", B_TRANSLATE("Composer:"), kMsgTrackEdited);
	fQuality = new BMenuField("quality", NULL, new BPopUpMenu("quality"));
	fQuality->SetToolTip(B_TRANSLATE("Quality"));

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

		// the group's title is its checkbox
		fEnabled[row] = new BCheckBox(kRowNames[row],
			B_TRANSLATE_NOCOLLECT(kRowTitles[row]), new BMessage(kMsgOutputChanged));
		fEnabled[row]->SetFont(be_bold_font);
		fEnabled[row]->SetValue(fSettings.formats[_RowFormat(row)].enabled);
	}

	BPopUpMenu* tagMenu = new BPopUpMenu("tags");
	for (const char* label : { "ID3v2.3", "ID3v2.3 + ID3v1" })
		tagMenu->AddItem(new BMenuItem(label, new BMessage(kMsgOutputChanged)));
	tagMenu->ItemAt(fSettings.id3v1 ? 1 : 0)->SetMarked(true);
	fTags = new BMenuField("tags", NULL, tagMenu);
	fTags->SetToolTip(B_TRANSLATE("ID3 tags\n"
		"ID3v2.3 (recommended) holds everything, including the cover.\n"
		"Adding ID3v1 helps very old players, but it cuts text at 30 characters."));

	// the format menus line up, with MP3's options under them
	auto leftAligned = [](std::initializer_list<BView*> views) {
		BGroupView* group = new BGroupView(B_HORIZONTAL, B_USE_SMALL_SPACING);
		for (BView* view : views)
			group->GroupLayout()->AddView(view, 0);
		group->GroupLayout()->AddItem(BSpaceLayoutItem::CreateGlue(), 1);
		return group;
	};
	BGroupView* losslessRow = leftAligned({ fFormat[1] });
	BGroupView* lossyRow = leftAligned({ fFormat[0] });
	BGroupView* options = leftAligned({ fQuality, fTags });
	_FillQualities();
	// the longest quality label sizes the menu, which then stays put
	fQuality->MenuBar()->SetExplicitMinSize(BSize(
		fQuality->MenuBar()->StringWidth(kMP3Qualities[3].label)
			+ be_plain_font->Size() * 3, B_SIZE_UNSET));
	_ShowLossyFormat();

	fPreview = Label("preview", B_TRUNCATE_MIDDLE);
	// however long the path, it mustn't widen the columns above it
	fPreview->SetExplicitPreferredSize(BSize(10, B_SIZE_UNSET));

	fAnimation = new RipAnimation();
	BGridLayout* rows = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING);
	BView* formats = new BView("formats", 0);
	formats->SetLayout(rows);
	// each group's checkbox is its title
	rows->AddView(fEnabled[1], 0, 0);
	rows->AddView(losslessRow, 1, 0);
	rows->AddView(fEnabled[0], 0, 1);
	rows->AddView(lossyRow, 1, 1);
	rows->AddView(options, 1, 2);
	rows->AddView(fPreview, 0, 3, 2);
	// as tall as everything beside it, to sit in the middle of that space
	rows->AddView(fAnimation, 2, 0, 1, 4);
	rows->SetColumnWeight(2, 10);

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
		.AddGroup(B_VERTICAL)
			.SetInsets(B_USE_WINDOW_SPACING)
			.AddGroup(B_HORIZONTAL)
				.AddGroup(B_VERTICAL, 0)
					.AddStrut(be_plain_font->Size() * 6)
					.Add(fPreviousMatch)
					.AddGlue()
				.End()
				.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
					.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
						.AddTextControl(fArtist, 0, 0, B_ALIGN_RIGHT, 1, 3)
						.AddTextControl(fTitle, 0, 1, B_ALIGN_RIGHT, 1, 3)
						.AddTextControl(fYear, 0, 2, B_ALIGN_RIGHT)
						.AddTextControl(fReleased, 2, 2, B_ALIGN_RIGHT)
						.AddTextControl(fGenre, 0, 3, B_ALIGN_RIGHT, 1, 3)
						.AddTextControl(fDiscNumber, 0, 4, B_ALIGN_RIGHT)
						.AddTextControl(fDiscCount, 2, 4, B_ALIGN_RIGHT)
						.Add(fCompilation, 1, 5, 3)
					.End()
					.AddGroup(B_HORIZONTAL)
						.Add(fMatchLabel, 10)
						.Add(fSourceMenu, 0)
					.End()
					.Add(fReleaseLabel)
					.AddGlue()
				.End()
				.AddGroup(B_VERTICAL, 0)
					.AddStrut(be_plain_font->Size() * 6)
					.Add(fNextMatch)
					.AddGlue()
				.End()
				.AddStrut(B_USE_DEFAULT_SPACING)
				.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
					.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
						.Add(fPreviousCover)
						.Add(fCoverView)
						.Add(fNextCover)
					.End()
					.Add(fCoverInfo)
					.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
						.AddMenuField(fLosslessCoverSize, 0, 0, B_ALIGN_RIGHT)
						.AddMenuField(fMP3CoverSize, 0, 1, B_ALIGN_RIGHT)
					.End()
					.Add(fSaveCover)
					.AddGlue()
				.End()
			.End()
			.Add(fTracks, 10)
			.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
				.AddTextControl(fTrackTitle, 0, 0, B_ALIGN_RIGHT)
				.AddTextControl(fTrackArtist, 2, 0, B_ALIGN_RIGHT)
				.AddTextControl(fTrackComposer, 0, 1, B_ALIGN_RIGHT, 1, 3)
				.SetColumnWeight(1, 3)
				.SetColumnWeight(3, 2)
			.End()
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
					{
						DriveInfo holder;
						fDriveName = IdentifyDrive(fDisc.device, holder) == B_OK
							? holder.Name() : BString();
						_SendPreferences();
					}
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

		case kMsgLibrary:
		case kMsgPrefsIndexes:
			_ShowLibrary();
			break;

		case kMsgLibrarySkipped:
			fSettings.skippedDrives.MakeEmpty();
			message->FindStrings("skip", &fSettings.skippedDrives);
			_SaveSettings();
			break;

		case kMsgPreferences:
			_ShowPreferences();
			break;

		case kMsgFirstRun:
			_ShowPreferences(true);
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

		case kMsgCoverSizes:
			// a later cover may already be showing
			if (fCoverPath == message->GetString("path", ""))
				_ShowCoverSizes(message);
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
			_ShowSource(source);
			break;
		}

		case kMsgPrefsLookup:
		{
			fSettings.preferredSource = message->GetInt32("preferred", SOURCE_MUSICBRAINZ);
			fSettings.useGnudb = message->GetBool("gnudb", false);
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
			CoverWindow* window = new CoverWindow(BMessenger(this), fCovers, fCoverID,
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
				_ShowLossyFormat();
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

		case kMsgOpenTagSync:
			_ShowTagSync();
			break;

		case kMsgTagCheckDone:
			_TagCheckDone(message);
			break;

		case kMsgPrefsTagSync:
			fSettings.tagSync = message->GetInt32("mode", 0);
			_SaveSettings();
			break;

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

		case kMsgPrefsCueSheet:
			fSettings.cueSheet = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgPrefsAlbumLog:
			fSettings.albumLog = message->GetInt32("be:value", 0) != 0;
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
	if (fTagCheckThread >= 0) {
		fTagCheckCancel = true;
		status_t result;
		wait_for_thread(fTagCheckThread, &result);
	}
	fSettings.frame = Frame();
	_SaveSettings();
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
		B_TRANSLATE("Drive offsets: AccurateRip's list"),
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
	ScanRequest* request = new ScanRequest{ BMessenger(this), ++fScanGeneration, email };
	StartThread(ScanThread, "disc scan", request);
	_UpdateControls();
}


void
MainWindow::_ClearDisc(const char* status)
{
	fDisc = Disc();
	fDriveName = "";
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
	fReleaseLabel->SetText("");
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
	if (preferred >= 0 && preferred < SOURCE_COUNT && !fSources[preferred].empty())
		return preferred;
	for (int32 source = 0; source < SOURCE_COUNT; source++) {
		if (!fSources[source].empty())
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


void
MainWindow::_UpdateSources()
{
	BMenu* menu = fSourceMenu->Menu();
	for (int32 source = 0; source < menu->CountItems(); source++) {
		BMenuItem* item = menu->ItemAt(source);
		BString label(SourceName(source));
		int32 count = fSources[source].size();
		if (source == SOURCE_GNUDB && !fSettings.useGnudb && count == 0)
			label << " " << B_TRANSLATE("(off)");
		else if (source != SOURCE_DISC)
			label << " (" << count << ")";
		item->SetLabel(label);
		item->SetEnabled(count > 0);
		item->SetMarked(source == fSource);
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
		fCovers.clear();
		for (const Album& album : matches) {
			if (album.hasCover)
				fCovers.push_back(album.releaseID);
		}
		fStatus->SetText(B_TRANSLATE("Ready."));
	}
	fSources[source] = matches;

	// only MusicBrainz knows an album's first release, so the others borrow it
	if (!fSources[SOURCE_MUSICBRAINZ].empty()) {
		const BString& year = fSources[SOURCE_MUSICBRAINZ].front().year;
		for (int32 other : { (int32)SOURCE_GNUDB, (int32)SOURCE_CDTEXT }) {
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
	// covers come from MusicBrainz whichever source is shown
	if (source == SOURCE_MUSICBRAINZ && !fCoverPinned && fCoverID.IsEmpty()
		&& !fCovers.empty())
		_SelectCover(fCovers.front());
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
	fYear->SetText(fAlbum.year);
	fReleased->SetText(fAlbum.releaseDate);
	fGenre->SetText(fAlbum.genre);
	fDiscNumber->SetText(BString() << fAlbum.disc);
	fDiscCount->SetText(BString() << fAlbum.discCount);
	fCompilation->SetValue(fAlbum.compilation);

	BString text;
	text.SetToFormat(B_TRANSLATE("Match %d of %d"), (int)index + 1, (int)fMatches.size());
	if (fSource == SOURCE_CDTEXT)
		text << "\n" << B_TRANSLATE("Text stored on the disc");
	else if (fSource == SOURCE_DISC)
		text << "\n" << B_TRANSLATE("What Haiku shows for the disc");
	else
		text << "\n" << fAlbum.MatchDescription();
	int32 newline = text.FindFirst('\n');
	fMatchLabel->SetText(newline < 0 ? text.String() : BString().SetTo(text, newline).String());
	fReleaseLabel->SetText(newline < 0 ? "" : text.String() + newline + 1);
	fReleaseLabel->SetToolTip(fReleaseLabel->Text());

	_FillTracks();
	_LoadCredits();
	// other sources have no covers, so they leave the one showing
	if (!fCoverPinned && fSource == SOURCE_MUSICBRAINZ)
		_SelectCover(fAlbum.hasCover ? fAlbum.releaseID : BString());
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
MainWindow::_ShowTrack()
{
	int32 index = _SelectedTrack();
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
	_ShowCoverSizes(NULL);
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
	fCoverInfo->SetText(info);
	fCoverInfo->SetToolTip(info.String());

	_ShowCoverSizes(NULL);
	if (bitmap != NULL) {
		SizeRequest* request = new SizeRequest{ BMessenger(this), path };
		StartThread(SizeThread, "cover sizes", request);
	}
	fCoverView->SetBitmap(bitmap, B_TRANSLATE("No cover"));
}


// Adds each choice's file size to both cover menus, or removes them.
void
MainWindow::_ShowCoverSizes(const BMessage* sizes)
{
	for (BMenuField* field : { fMP3CoverSize, fLosslessCoverSize }) {
		BMenu* menu = field->Menu();
		for (int32 i = 0; i < menu->CountItems(); i++) {
			BString label(B_TRANSLATE_NOCOLLECT(kCoverLabels[i]));
			int64 size = sizes != NULL ? sizes->GetInt64("size", i, -1) : -1;
			if (size >= 0) {
				char readable[32];
				string_for_size(size, readable, sizeof(readable));
				label << " (" << readable << ")";
			}
			BMenuItem* item = menu->ItemAt(i);
			item->SetLabel(label);
			// the closed menu keeps its own copy of the chosen label
			if (item->IsMarked() && field->MenuBar()->ItemAt(0) != NULL)
				field->MenuBar()->ItemAt(0)->SetLabel(label);
		}
	}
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
MainWindow::_ShowLossyFormat()
{
	// only MP3 has a choice of tags
	bool mp3 = fSettings.lossyFormat == FORMAT_MP3;
	if (mp3 && fTags->IsHidden(fTags))
		fTags->Show();
	else if (!mp3 && !fTags->IsHidden(fTags))
		fTags->Hide();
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
	BString text;
	int32 index = std::max((int32)0, _SelectedTrack());
	// lossless first, as in the window
	for (int32 row = kRows - 1; row >= 0 && index < (int32)fAlbum.tracks.size(); row--) {
		if (fEnabled[row]->Value() != B_CONTROL_ON)
			continue;
		Output output;
		output.format = _RowFormat(row);
		output.folder = fSettings.formats[output.format].folder;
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
	bool ripping = fRipThread >= 0;
	bool disc = !fAlbum.tracks.empty();
	bool tracks = false;
	for (const Track& track : fAlbum.tracks)
		tracks = tracks || track.selected;
	bool formats = false;
	for (BCheckBox* box : fEnabled)
		formats = formats || box->Value() == B_CONTROL_ON;

	fSourceMenu->SetEnabled(!ripping && disc);
	fEjectButton->SetEnabled(!ripping && disc);
	BMenuItem* eject = KeyMenuBar()->FindItem(kMsgEjectDisc);
	if (eject != NULL)
		eject->SetEnabled(!ripping && disc);
	fPreviousMatch->SetEnabled(!ripping && fMatches.size() > 1);
	fNextMatch->SetEnabled(!ripping && fMatches.size() > 1);
	fPreviousCover->SetEnabled(!ripping && !fCovers.empty());
	fNextCover->SetEnabled(!ripping && !fCovers.empty());
	for (BTextControl* control : { fArtist, fTitle, fYear, fReleased, fGenre, fDiscNumber,
			fDiscCount, fTrackTitle, fTrackArtist, fTrackComposer })
		control->SetEnabled(!ripping && disc);
	fCompilation->SetEnabled(!ripping && disc);
	for (int32 row = 0; row < kRows; row++) {
		// an unchecked group's settings are greyed
		bool on = !ripping && fEnabled[row]->Value() == B_CONTROL_ON;
		fEnabled[row]->SetEnabled(!ripping);
		fFormat[row]->SetEnabled(on);
	}
	bool lossyOn = !ripping && fEnabled[0]->Value() == B_CONTROL_ON;
	fQuality->SetEnabled(lossyOn);
	fTags->SetEnabled(lossyOn);
	fMP3CoverSize->SetEnabled(!ripping);
	fLosslessCoverSize->SetEnabled(!ripping);
	fSaveCover->SetEnabled(!ripping);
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
			if (strcmp(Extension(job.outputs[a].format), Extension(job.outputs[b].format)) == 0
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


void
MainWindow::_ShowPreferences(bool welcome)
{
	if (!fPreferencesWindow.IsValid()) {
		PreferencesWindow* window = new PreferencesWindow(BMessenger(this), welcome,
			fSettings.driveOffsets, fSettings.offsetSources, fSettings.driveWarmUp,
			fSettings.warmUp,
			fSettings.carefulRead);
		fPreferencesWindow = BMessenger(window);
		window->Show();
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
	message.AddInt32("tag sync", fSettings.tagSync);
	message.AddBool("album log", fSettings.albumLog);
	message.AddInt32("preferred", fSettings.preferredSource);
	message.AddBool("gnudb", fSettings.useGnudb);
	message.AddString("email", fSettings.gnudbEmail);
	message.AddBool("careful", fSettings.carefulRead);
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
		else if (output.format == FORMAT_FLAC)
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

		std::vector<const MusicIndex*> missing = MissingStandardIndexes(ref.device);
		bool needed = false;
		BString names;
		for (const MusicIndex* index : missing) {
			needed = needed || index->written;
			names << "\n    " << index->attribute;
		}
		if (!needed)
			continue;

		text.SetToFormat(B_TRANSLATE("The drive \"%s\" is missing music indexes. Add them "
			"so searches find the new files?"), drive);
		text << names << "\n\n" << B_TRANSLATE("Music already on the drive also needs "
			"re-indexing, from the Library menu.");
		BAlert* alert = new BAlert("indexes", text, B_TRANSLATE("Cancel"),
			B_TRANSLATE("Rip without"), B_TRANSLATE("Add and rip"));
		alert->SetShortcut(0, B_ESCAPE);
		int32 choice = alert->Go();
		if (choice == 0)
			return false;
		if (choice != 2)
			continue;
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
	if (FindDisc(current) != B_OK || current.id != fDisc.id) {
		_Scan();
		return;
	}
	for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
		fAlbum.tracks[i].path = current.info.tracks[i].path;
		fAlbum.tracks[i].startFrame = current.info.tracks[i].startFrame;
	}

	// a careful second go reads just the chosen tracks and replaces their files
	const bool again = !fAgain.empty();
	RipJob job;
	job.album = fAlbum;
	if (again) {
		for (size_t i = 0; i < job.album.tracks.size(); i++)
			job.album.tracks[i].selected = fAgain.count(i) > 0;
	}
	job.coverPath = fCoverPath;
	job.device = current.device;
	DriveInfo ripDrive;
	const bool knownDrive = IdentifyDrive(current.device, ripDrive) == B_OK;
	const BString driveName = knownDrive ? ripDrive.Name() : BString();
	job.directRead = true;
	job.careful = fSettings.carefulRead || again;
	job.warmUp = fSettings.WarmUpFor(driveName);
	job.cueSheet = fSettings.cueSheet;
	job.albumLog = fSettings.albumLog;
	job.replace = again;
	if ((job.directRead || job.careful) && knownDrive)
		job.readOffset = fSettings.driveOffsets.GetInt32(ripDrive.Name(), 0);
	fRipOffset = job.readOffset;
	job.mp3CoverEdge = fSettings.mp3CoverEdge;
	job.losslessCoverEdge = fSettings.losslessCoverEdge;
	job.saveCover = fSettings.saveCover;
	if (fSettings.applyLayout)
		job.layout = fSettings.layout;
	job.id3v1 = fSettings.id3v1;
	job.discID = fDisc.id;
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
		if (IsLossy(output.format)) {
			int32 count;
			const Quality* qualities = Qualities(output.format, count);
			int32 chosen = fSettings.quality[output.format];
			output.quality = qualities[chosen >= 0 && chosen < count ? chosen : 0].argument;
		}
		job.outputs.push_back(output);
	}
	if (job.outputs.empty() || !_CheckTools(job) || !_PrepareFolders(job)
		|| !_CheckIndexes(job))
		return;
	if (fCreditsPending.count(fAlbum.releaseID) > 0) {
		BAlert* alert = new BAlert("credits",
			B_TRANSLATE("Composer and ISRC details are still loading."),
			B_TRANSLATE("Wait"), B_TRANSLATE("Rip without them"));
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 0)
			return;
	}

	int32 existing = 0;
	for (const Track& track : job.album.tracks) {
		for (const Output& output : job.outputs) {
			if (track.selected && BEntry(OutputPath(job.album, track, output).String()).Exists())
				existing++;
		}
	}
	if (existing > 0 && !again) {
		BString text;
		text.SetToFormat(B_TRANSLATE("Files that already exist: %d."), (int)existing);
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
	if (!ClaimDrive()) {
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
	fStatuses.assign(fAlbum.tracks.size(), "");
	for (size_t i = 0; i < fAlbum.tracks.size(); i++)
		_UpdateRow(i);
	fProgress->SetTo(0);

	RipRequest* request = new RipRequest{ job, BMessenger(this), &fCancel };
	fRipStarted = system_time();
	fRipTime = 0;
	fStage = "";
	fStageTrack = -1;
	fReadSpeed = 0;
	fEncodeSpeed = 0;
	fEncodeFormat = -1;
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
	_ShowStats();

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
	if (succeeded)
		fProgress->SetTo(1);
	fRipDone = succeeded;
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
	const bool eject = succeeded && uncertain == 0 && message->GetInt32("ok", 0) > 0
		&& fSettings.ejectWhenDone;
	if (eject && !offer)
		_EjectAfterRip(summary);

	BString report(message->GetString("report", ""));
	if (report.IsEmpty() && !offer)
		return;
	BString text(summary);
	text << "\n\n" << report;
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
	BAlert* alert = canceled
		? new BAlert("careful", text, B_TRANSLATE("Not now"), those.String(), NULL,
			B_WIDTH_AS_USUAL, B_WARNING_ALERT)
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
	if (!canceled && choice == 1)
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
		: B_TRANSLATE("Total time: %d:%02d"), (int)(seconds / 60), (int)(seconds % 60));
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
	if (fRipOffset != 0) {
		part.SetToFormat(B_TRANSLATE("Offset: %+d"), (int)fRipOffset);
		text << " · " << part;
	}
	fStats->SetText(text);
	fStats->SetToolTip(text.String());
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
	else
		fAnimation->Finish(folder, names);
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
	add(queries, B_TRANSLATE("Tracks read only once"), "Rip:Check==\"Single read\"");
	add(queries, B_TRANSLATE("Tracks where a second read agreed"),
		"Rip:Check==\"Second read agreed\"");
	queries->AddSeparatorItem();
	add(queries, B_TRANSLATE("Read carefully"), "Rip:Method==\"Careful\"");
	add(queries, B_TRANSLATE("Read directly from the drive"), "Rip:Method==\"Direct\"");
	add(queries, B_TRANSLATE("Read without offset correction"),
		"Rip:Method==\"CD file system\"");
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
	}
}


void
MainWindow::_ShowTagSync()
{
	if (!fTagSyncWindow.IsValid()) {
		TagSyncWindow* window = new TagSyncWindow(_MusicFolders());
		fTagSyncWindow = BMessenger(window);
		window->Show();
	}
	fTagSyncWindow.SendMessage(kMsgTagSyncShow);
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


// Once per launch: files whose attributes were edited since the last time, and
// whether their tags still match. Only ever looks at the folders music is saved in.
void
MainWindow::_StartTagCheck()
{
	if (fSettings.tagSync == 2) {
		// never means changes made meanwhile aren't news when it's turned back on
		fSettings.tagCheckedAt = time(NULL);
		_SaveSettings();
		return;
	}
	// the first time there's no past to look back on; the window checks everything
	if (fSettings.tagCheckedAt == 0) {
		fSettings.tagCheckedAt = time(NULL);
		_SaveSettings();
		return;
	}
	TagCheckRequest* request = new TagCheckRequest;
	request->folders = _MusicFolders();
	if (request->folders.empty()) {
		delete request;
		return;
	}
	request->since = fSettings.tagCheckedAt;
	request->apply = fSettings.tagSync == 1;
	request->minAge = kTagCheckMinAge;
	request->target = BMessenger(this);
	request->cancel = &fTagCheckCancel;
	fTagCheckCancel = false;
	fTagCheckThread = spawn_thread(TagCheckThread, "tag check", B_LOW_PRIORITY, request);
	resume_thread(fTagCheckThread);
}


void
MainWindow::_TagCheckDone(BMessage* message)
{
	fTagCheckThread = -1;
	// a check that was cut short starts from the same time next launch
	if (!message->GetBool("canceled", false)) {
		fSettings.tagCheckedAt = (time_t)message->GetInt64("started", time(NULL));
		_SaveSettings();
	}

	int32 differing = message->GetInt32("differing", 0);
	int32 updated = message->GetInt32("updated", 0);
	if (differing == 0 && updated == 0)
		return;
	BString text;
	if (updated > 0) {
		text.SetToFormat(B_TRANSLATE("Updated the tags in %d files to match their "
			"attributes."), (int)updated);
	} else {
		text.SetToFormat(B_TRANSLATE("%d files have attributes that differ from their "
			"tags. Click to update the tags."), (int)differing);
	}
	BNotification notification(B_INFORMATION_NOTIFICATION);
	notification.SetGroup("CD Masher");
	notification.SetMessageID("tag check");
	notification.SetTitle(B_TRANSLATE("Tags and attributes"));
	notification.SetContent(text);
	if (updated == 0) {
		notification.SetOnClickApp("application/x-vnd.OJDorson-CDMasher");
		notification.AddOnClickArg("--update-tags");
	}
	notification.Send();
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


void
MainWindow::_SaveSettings()
{
	// only the chosen format in each group is ever on
	for (FormatSettings& format : fSettings.formats)
		format.enabled = false;
	for (int32 row = 0; row < kRows; row++)
		fSettings.formats[_RowFormat(row)].enabled = fEnabled[row]->Value() == B_CONTROL_ON;
	BMenuItem* marked = fQuality->Menu()->FindMarked();
	if (marked != NULL)
		fSettings.quality[fSettings.lossyFormat] = fQuality->Menu()->IndexOf(marked);
	BMenuItem* tags = fTags->Menu()->FindMarked();
	if (tags != NULL)
		fSettings.id3v1 = fTags->Menu()->IndexOf(tags) == 1;
	fSettings.mp3CoverEdge = ChosenEdge(fMP3CoverSize, fSettings.mp3CoverEdge);
	fSettings.losslessCoverEdge = ChosenEdge(fLosslessCoverSize, fSettings.losslessCoverEdge);
	fSettings.saveCover = fSaveCover->Value() == B_CONTROL_ON;
	fSettings.ejectWhenDone = fEject->Value() == B_CONTROL_ON;
	fSettings.ripWhenInserted = fAutoRip->Value() == B_CONTROL_ON;
	if (!fCarefulForNow)
		fSettings.carefulRead = fCareful->Value() == B_CONTROL_ON;
	_SendPreferences();
	fSettings.columns.MakeEmpty();
	fTracks->SaveState(&fSettings.columns);
	fSettings.Save();
}
