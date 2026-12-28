#include "BackupPrompt.h"
#include "OfferApp.h"
#include "GenreChoice.h"
#include "MainWindow.h"
#include "ClearRows.h"

#include "LibraryCheck.h"
#include "NameSearch.h"
#include "TrackSelection.h"
#include "Substitute.h"
#include "UnverifiedTracks.h"
#include <mutex>

#include <future>
#include <thread>
#include "AccurateRip.h"
#include "Tray.h"

#include <AboutWindow.h>
#include <Autolock.h>
#include <fs_attr.h>
#include <Node.h>
#include <Alert.h>
#include <fs_index.h>
#include <fs_volume.h>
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
#include <Menu.h>
#include <Invoker.h>
#include <MenuBar.h>
#include <TabView.h>
#include <ToolTip.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <SeparatorItem.h>
#include <MessageRunner.h>
#include <Notification.h>
#include <Url.h>
#include <Path.h>
#include <FindDirectory.h>
#include <MessageFilter.h>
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

#include "Genres.h"
#include "Suite.h"
#include <math.h>
#include <map>

#include "DrivePage.h"
#include "CarefulReader.h"
#include "CoverView.h"
#include "QueryFile.h"
#include "RipAnimation.h"
#include "RipLog.h"
#include "GuideLink.h"
#include "UserGuideWindow.h"
#include "WrappedText.h"
#include "DriveInfo.h"
#include "DriveReport.h"
#include "Cleanup.h"
#include "DriveLog.h"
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

static int32 CleanupThread(void* data);

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


enum {
	kMsgScan = 'scan',
	kMsgLookUpAgain = 'luAg',
	kMsgForgetSaved = 'fgSv',
	kMsgDiscFound = 'dscF',
	kMsgReleases = 'rels',
	kMsgCoverReady = 'cvrR',
	kMsgCredits = 'crdt',
	kMsgCoverCandidates = 'cvCd',
	kMsgCoverMeasured = 'cvMs',
	kMsgSearchByName = 'srNm',
	kMsgAdviceAction = 'adAc',
	kMsgLibraryChecked = 'lbCk',
	kMsgLayoutFound = 'lyFd',
	kMsgLayoutApplied = 'lyAd',
	kMsgLibraryAnswer = 'lbAn',
	kMsgReleaseLoaded = 'rlLd',
	kMsgLibrary = 'lbry',
	kMsgOpenPantry = 'opPn',
	kMsgOpenDumbwaiter = 'opDw',
	kMsgPreferences = 'stup',
	kMsgDeskbar = 'dskb',
	kMsgDesktop = 'dskT',
	kMsgDriveWidgets = 'dkWd',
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
	kMsgSetupOneFolder = 'stOf',
	kMsgOneFolderChosen = 'stOc',
	kMsgTargetChosen = 'lyTg',
	kMsgPreviousMatch = 'mPrv',
	kMsgNextMatch = 'mNxt',
	kMsgPreviousCover = 'cPrv',
	kMsgNextCover = 'cNxt',
	kMsgEdited = 'edit',
	kMsgPickGenre = 'gnPk',
	kMsgArtistSettled = 'arSt',
	kMsgRipAlertAnswer = 'raAn',
	kMsgShowMonitor = 'mnSh',
	kMsgTrackSelected = 'tSel',
	kMsgTrackEdited = 'tEdt',
	kMsgToggleTrack = 'tTgl',
	kMsgTrackOnly = 'trOn',
	kMsgTrackAllBut = 'trBt',
	kMsgSelectAllTracks = 'trAl',
	kMsgMergeAnswer = 'mrgA',
	kMsgRecoverTrack = 'rcTk',
	kMsgOffsetAnswer = 'ofAn',
	kMsgSubstitute = 'sbTr',
	kMsgSubstituteAnswer = 'sbAn',
	kMsgSubstituteReleases = 'sbRl',
	kMsgStruggleStop = 'sgSt',
	kMsgStruggleAnother = 'sgAn',
	kMsgStruggleSend = 'sgSd',
	kMsgStruggleKeep = 'sgKp',
	kMsgBannerTry = 'bnTr',
	kMsgSessionAnswer = 'ssAn',
	kMsgReportAnswered = 'rpAn',
	kMsgNoticeAct = 'ntA1',
	kMsgNoticeAct2 = 'ntA2',
	kMsgNoticeClose = 'ntCl',
	kMsgBannerMore = 'bnMr',
	kMsgSendDisc = 'sdDs',
	kMsgBannerCopy = 'bnCp',
	kMsgBannerForget = 'bnFg',
	kMsgGoToDrive = 'goDr',
	kMsgShowUnverified = 'shUv',
	kMsgStartupChecks = 'stCk',
	kMsgRetentionAnswer = 'rtAn',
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
	kMsgStop = 'stop',
	kMsgShowDriveReport = 'drRs'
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
	125000, 176400 };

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

	// every track is chosen only by default: the marks are drawn faintly
	void SetByDefault(bool byDefault)
	{
		fByDefault = byDefault;
	}

	virtual void DrawField(BField* field, BRect rect, BView* parent)
	{
		if (!fByDefault) {
			BStringColumn::DrawField(field, rect, parent);
			return;
		}
		const rgb_color text = parent->HighColor();
		const rgb_color back = parent->LowColor();
		parent->SetHighColor(mix_color(text, back, 150));
		BStringColumn::DrawField(field, rect, parent);
		parent->SetHighColor(text);
	}

	virtual void MouseDown(BColumnListView* parent, BRow* row, BField* field,
		BRect fieldRect, BPoint point, uint32 buttons)
	{
		if (buttons == B_PRIMARY_MOUSE_BUTTON) {
			BMessage message(kMsgRipClicked);
			message.AddPointer("row", row);
			message.AddInt32("modifiers", modifiers());
			parent->Window()->PostMessage(&message);
		}
	}

private:
	bool	fByDefault = true;
};


// a line saying what a rip will save; a click opens Preferences, where that is chosen
class SummaryView : public BStringView {
public:
	SummaryView()
		:
		BStringView("summary", "")
	{
		SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		SetTruncation(B_TRUNCATE_END);
		SetToolTip(B_TRANSLATE("What a rip will save. Click to change it in Preferences."));
	}

	virtual void AttachedToWindow()
	{
		BStringView::AttachedToWindow();
		SetFont(be_bold_font);
	}

	virtual void MouseDown(BPoint where)
	{
		if (Window() != NULL)
		{
			// the Ripping tab, which is where this is chosen
			BMessage show(kMsgSetupPrefs);
			show.AddInt32("tab", 0);
			Window()->PostMessage(&show);
		}
	}

};


struct ScanRequest {
	BMessenger	target;
	int32		generation;
	BString		device;			// the drive to read, or empty for the first with a disc
	BString		gnudbEmail;		// empty unless gnudb is on
	bool		useMusicBrainz = true;
	bool		useCDText = true;
	bool		useDiscogs = false;	// on, and the token is set
	bool		mount = false;		// mount discs that nobody has mounted: only as the app opens
	BMessage	releases;			// the release chosen for each disc, by disc ID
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
	status_t status = FindDisc(*disc, request->device);
	// only as the app opens, so a disc unmounted on purpose stays that way
	if (status == B_ENTRY_NOT_FOUND && request->mount && MountAudioCD())
		status = FindDisc(*disc, request->device);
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
		// The drive is read for the barcode (quick unless the disc is still spinning up) while
		// the network is asked. The disc's own text is read only on request: some drives take
		// ten seconds over it, and all the others on their controller wait.
		std::promise<BString> barcodePromise;
		std::future<BString> barcodeFuture = barcodePromise.get_future();
		std::thread reading([&] {
			barcodePromise.set_value(ReadDiscBarcode(copy));
			TraceScan("barcode read");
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
		// a release chosen by hand is found again, even when MusicBrainz doesn't list this disc
		BString remembered;
		if (request->useMusicBrainz && request->releases.FindString(copy.id.String(),
				&remembered) == B_OK && !remembered.IsEmpty()) {
			bool listed = false;
			for (const Album& album : *matches)
				listed = listed || album.releaseID == remembered;
			Album chosen;
			if (!listed && LookUpReleaseByID(copy, remembered, chosen) == B_OK) {
				matches->insert(matches->begin(), chosen);
				result = B_OK;
			}
		}
		copy.barcode = barcodeFuture.get();
		RankByDisc(*matches, copy.barcode);
		// Discogs is searched by barcode and by names, so it borrows the best name found
		Album named = copy.info;
		if (!matches->empty())
			named = matches->front();
		SendMatches(*request, kMsgReleases, SOURCE_MUSICBRAINZ, result, matches);

		if (request->useDiscogs) {
			matches = new std::vector<Album>;
			std::vector<bigtime_t> lengths;
			for (const Track& track : copy.info.tracks) {
				if (track.number >= copy.firstTrack)
					lengths.push_back(track.length);
			}
			result = LookUpDiscogs(named.artist, named.title, copy.barcode,
				AccurateRipTrackCount(copy.offsets, copy.firstTrack), lengths, *matches);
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


// How big each picture on offer is, measured once: the largest is usually the best quality.
static BLocker sCoverSizeLock("cover sizes");
static std::map<std::string, std::pair<int32, int32> > sCoverSizes;


static bool
KnownCoverSize(const BString& id, int32& width, int32& height)
{
	BAutolock lock(sCoverSizeLock);
	const auto found = sCoverSizes.find(id.String());
	if (found == sCoverSizes.end())
		return false;
	width = found->second.first;
	height = found->second.second;
	return true;
}


// Looking through a drive's folders for albums can take a while, so it is done off the window's
// thread, and so is giving them the layout.
struct LayoutRequest {
	BMessenger				target;
	BString					folder;
	std::vector<BString>	folders;	// for applying
	BMessage				layout;
	bool					apply;
};


static int32
LayoutThread(void* data)
{
	LayoutRequest* request = static_cast<LayoutRequest*>(data);
	if (!request->apply) {
		BStringList folders;
		FindAudioFolders(request->folder.String(), folders);
		BMessage found(kMsgLayoutFound);
		int32 custom = 0;
		for (int32 i = 0; i < folders.CountStrings(); i++) {
			found.AddString("folder", folders.StringAt(i));
			custom += HasLayout(folders.StringAt(i)) ? 1 : 0;
		}
		found.AddInt32("custom", custom);
		request->target.SendMessage(&found);
	} else {
		int32 failed = 0;
		for (const BString& folder : request->folders)
			failed += ApplyLayout(folder.String(), request->layout) != B_OK ? 1 : 0;
		BMessage done(kMsgLayoutApplied);
		done.AddInt32("failed", failed);
		done.AddInt32("count", request->folders.size());
		request->target.SendMessage(&done);
	}
	delete request;
	return 0;
}


struct LibraryRequest {
	BMessenger				target;
	int32					generation;
	BString					key;
	BString					discID;
	std::vector<BString>	folders;
};


static int32
LibraryThread(void* data)
{
	LibraryRequest* request = static_cast<LibraryRequest*>(data);
	const LibraryReport report = CheckLibrary(request->discID, request->folders);
	BMessage done(kMsgLibraryChecked);
	done.AddInt32("generation", request->generation);
	done.AddString("key", request->key);
	for (int32 track : report.tracks)
		done.AddInt32("track", track);
	for (int32 track : report.verified)
		done.AddInt32("verified", track);
	// by format: "have:<extension>" and "good:<extension>" hold the track numbers
	for (const auto& entry : report.inFormat) {
		done.AddString("extension", entry.first);
		for (int32 track : entry.second)
			done.AddInt32(BString("have:") << entry.first, track);
	}
	for (const auto& entry : report.goodInFormat) {
		for (int32 track : entry.second)
			done.AddInt32(BString("good:") << entry.first, track);
	}
	done.AddString("folder", report.folder);
	request->target.SendMessage(&done);
	delete request;
	return 0;
}


struct ReleaseRequest {
	BMessenger	target;
	int32		generation;
	Disc		disc;
	BString		release;
};


static int32
ReleaseThread(void* data)
{
	ReleaseRequest* request = static_cast<ReleaseRequest*>(data);
	Album* album = new Album;
	status_t status;
	if (request->release.FindFirst("discogs:") == 0) {
		const Disc& disc = request->disc;
		std::vector<bigtime_t> lengths;
		for (const Track& track : disc.info.tracks) {
			if (track.number >= disc.firstTrack)
				lengths.push_back(track.length);
		}
		BString number(request->release);
		number.Remove(0, 8);
		status = LookUpDiscogsByID(number, AccurateRipTrackCount(disc.offsets, disc.firstTrack),
			lengths, *album);
	} else
		status = LookUpReleaseByID(request->disc, request->release, *album);
	BMessage done(kMsgReleaseLoaded);
	done.AddInt32("generation", request->generation);
	done.AddInt32("status", status);
	done.AddPointer("album", album);
	request->target.SendMessage(&done);
	delete request;
	return 0;
}


struct CoverProbe {
	BMessenger			target;
	int32				generation;
	std::vector<BString>	ids;
};


static int32
CoverProbeThread(void* data)
{
	CoverProbe* request = static_cast<CoverProbe*>(data);
	for (const BString& id : request->ids) {
		BString path;
		int32 width = 0, height = 0;
		if (FetchCover(id, path) == B_OK)
			CoverPixelSize(path, width, height);
		BAutolock lock(sCoverSizeLock);
		sCoverSizes[id.String()] = { width, height };
	}
	BMessage done(kMsgCoverMeasured);
	done.AddInt32("generation", request->generation);
	request->target.SendMessage(&done);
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


// A button takes the width its label needs and no more.
static void
TightenButton(BButton* button)
{
	button->SetExplicitMaxSize(BSize(B_SIZE_UNSET, B_SIZE_UNSET));
	button->InvalidateLayout();
	button->SetExplicitMaxSize(BSize(button->PreferredSize().width, B_SIZE_UNSET));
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
	BString				device;			// the drive that was claimed
};


static int32
RipThread(void* data)
{
	RipRequest* request = static_cast<RipRequest*>(data);
	RunRipJob(request->job, request->target, *request->cancel);
	if (request->claimed)
		ReleaseDrive(request->device);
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


// The genre list as a menu beside the Genre field. A genre already in the field is ticked.
class GenreMenu : public BPopUpMenu {
public:
	GenreMenu(BTextControl* field)
		:
		BPopUpMenu(B_TRANSLATE("Choose" B_UTF8_ELLIPSIS), false, false),
		fField(field)
	{
		GenreList list = GenreList::Make(UserGenres());
		for (const std::string& top : list.TopLevel()) {
			std::vector<std::string> children = list.Children(top);
			if (children.empty()) {
				AddItem(_Item(top));
				continue;
			}
			BMenu* sub = new BMenu(top.c_str());
			sub->AddItem(_Item(top));
			sub->AddSeparatorItem();
			for (const std::string& child : children)
				sub->AddItem(_Item(child));
			AddItem(sub);
		}
	}

	virtual void AttachedToWindow()
	{
		BPopUpMenu::AttachedToWindow();
		std::vector<std::string> now = GenreList::Split(fField->Text());
		_Tick(this, now);
	}

private:
	BMenuItem* _Item(const std::string& name)
	{
		BMessage* pick = new BMessage(kMsgPickGenre);
		pick->AddString("genre", name.c_str());
		return new BMenuItem(name.c_str(), pick);
	}

	// a submenu is ticked when something inside it is
	bool _Tick(BMenu* menu, const std::vector<std::string>& now)
	{
		bool any = false;
		for (int32 i = 0; i < menu->CountItems(); i++) {
			BMenuItem* item = menu->ItemAt(i);
			bool ticked = false;
			if (item->Submenu() != NULL)
				ticked = _Tick(item->Submenu(), now);
			else if (item->Message() != NULL) {
				item->SetTarget(fField->Window());
				ticked = std::find(now.begin(), now.end(),
					std::string(item->Message()->GetString("genre", ""))) != now.end();
			}
			item->SetMarked(ticked);
			any = any || ticked;
		}
		return any;
	}

	BTextControl*	fField;
};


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

	// closes without waiting for the window's thread
	void DismissLater()
	{
		fDismissed = true;
		PostMessage(B_QUIT_REQUESTED);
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


DiscPanel::DiscPanel(Settings& settings, PanelShared& shared, const BString& device,
	bool settle)
	:
	BView("disc panel", 0),
	fSettings(settings),
	fShared(shared),
	fSettle(settle),
	fMatch(-1),
	fEdited(false),
	fScanGeneration(0),
	fCover(-1),
	fCoverPinned(false),
	fCoverLoading(false),
	fRipThread(-1),
	fCancel(false),
	fTrackWindow(NULL),
	fDriveChoice(device),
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
	_BuildLayout();
	_UpdateFolders();
}




DiscPanel::~DiscPanel()
{
	// the rip thread reads into this panel's memory and holds its cancel flag; a read still
	// inside the drive driver when they go can panic the kernel, so it ends first
	if (fRipThread >= 0) {
		fCancel = true;
		status_t result;
		wait_for_thread(fRipThread, &result);
		fRipThread = -1;
	}
	if (fMenuFilter != NULL && fFilterWindow != NULL && fFilterWindow->Lock()) {
		fFilterWindow->RemoveCommonFilter(fMenuFilter);
		fFilterWindow->Unlock();
		delete fMenuFilter;
	}
	if (fTrackWindow != NULL)
		fTrackWindow->DismissLater();
	fCoverWindow.SendMessage(B_QUIT_REQUESTED);
	delete fFolderPanel;
	delete fLayoutPanel;
	delete fClock;
	delete fCountdownClock;
	delete fArtistTimer;
	fVolumes.StopWatching();
	TrayForget(this);
}


// Everything that needs a looper to send messages to waits until the panel is in a window.
void
DiscPanel::AttachedToWindow()
{
	BView::AttachedToWindow();
	// moved between tabs, it attaches again; its set-up is done once
	if (fStarted)
		return;
	fStarted = true;
	_SetTargets(this);
	// a right-click on a track opens its menu
	class TrackMenuFilter : public BMessageFilter {
	public:
		TrackMenuFilter(DiscPanel* panel)
			:
			BMessageFilter(B_MOUSE_DOWN),
			fPanel(panel)
		{
		}

		virtual filter_result Filter(BMessage* message, BHandler** target)
		{
			int32 buttons = 0;
			BPoint screen;
			if (message->FindInt32("buttons", &buttons) != B_OK
					|| (buttons & B_SECONDARY_MOUSE_BUTTON) == 0
					|| message->FindPoint("screen_where", &screen) != B_OK)
				return B_DISPATCH_MESSAGE;
			return fPanel->TrackMenuAt(screen) ? B_SKIP_MESSAGE : B_DISPATCH_MESSAGE;
		}

	private:
		DiscPanel*	fPanel;
	};
	fMenuFilter = new TrackMenuFilter(this);
	fFilterWindow = Window();
	fFilterWindow->AddCommonFilter(fMenuFilter);
	fTrackWindow = new TrackWindow(BMessenger(this), fTrackTitle, fTrackArtist,
		fTrackComposer, fOutputLabel, fPreview, fTrackInfo);
	{
		BAutolock trackLock(fTrackWindow);
		for (BTextControl* control : { fTrackTitle, fTrackArtist, fTrackComposer })
			control->SetTarget(this);
	}
	Window()->SetDefaultButton(fRip);
	fVolumes.StartWatching(this);
	if (fSettle)
	{
		BMessage scan(kMsgScan);
		BMessageRunner::StartSending(BMessenger(this), &scan, 3000000, 1);
	}
	else {
		_BuildPreferences(!fSettings.setupShown);
		_Scan();
	}
}


void
DiscPanel::SetDrive(const BString& device)
{
	if (device == fDriveChoice)
		return;
	fDriveChoice = device;
	fEjectedOutcome = "";
	if (fRipThread < 0)
		_Scan();
}


void
DiscPanel::Selected(bool selected)
{
	fSelected = selected;
	if (selected) {
		Window()->SetDefaultButton(fRip);
		_UpdateControls();
		CheckDiscStillThere();
	}
}


struct DiscCheck {
	BString	device;
	BString	mountPoint;
};


static int32
DiscCheckThread(void* data)
{
	DiscCheck* check = static_cast<DiscCheck*>(data);
	// the volume's watcher then clears the tab
	if (DriveHasNoMedium(check->device))
		fs_unmount_volume(check->mountPoint, B_FORCE_UNMOUNT);
	delete check;
	return 0;
}


// A drive can take a disc out without Haiku noticing, which leaves a ghost tab. When the tab is
// looked at, the drive is asked whether it still has one.
void
DiscPanel::CheckDiscStillThere()
{
	if (fDisc.id.IsEmpty() || fDisc.mountPoint.IsEmpty() || Busy())
		return;
	StartThread(DiscCheckThread, "check disc", new DiscCheck{ fDisc.device, fDisc.mountPoint });
}


bool
DiscPanel::Busy() const
{
	return fRipThread >= 0 || !fEjectedOutcome.IsEmpty();
}


bool
DiscPanel::HasDisc() const
{
	return !fAlbum.tracks.empty();
}


float
DiscPanel::Progress() const
{
	return fRipThread >= 0 ? fProgress->CurrentValue() : -1;
}


// What the tab says: the disc, and how far it is while ripping.
BString
DiscPanel::DiscTitle() const
{
	BString title = fAlbum.title;
	if (title.IsEmpty())
		title = B_TRANSLATE("No disc");
	title.TruncateChars(24);
	// two discs of one set would otherwise read alike
	if (fAlbum.discCount > 1 && fAlbum.disc > 0) {
		BString disc;
		disc.SetToFormat(B_TRANSLATE(" (disc %d)"), (int)fAlbum.disc);
		title << disc;
	}
	return title;
}


// Controls made without a target send to the panel, not to the window around it.
void
DiscPanel::_SetTargets(BView* parent)
{
	for (int32 i = 0; i < parent->CountChildren(); i++) {
		BView* child = parent->ChildAt(i);
		BControl* control = dynamic_cast<BControl*>(child);
		if (control != NULL && !control->Messenger().IsValid())
			control->SetTarget(this);
		_SetTargets(child);
	}
}


void
DiscPanel::WindowShown()
{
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
DiscPanel::PostMessage(uint32 what)
{
	BMessenger(this).SendMessage(what);
}


void
DiscPanel::PostMessage(BMessage* message)
{
	BMessenger(this).SendMessage(message);
}


void
DiscPanel::_BuildLayout()
{
	fArtist = Field("album artist", B_TRANSLATE("Album artist:"), kMsgEdited);
	fTitle = Field("album", B_TRANSLATE("Album:"), kMsgEdited);
	fYear = Field("year", B_TRANSLATE("Year:"), kMsgEdited);
	fReleased = Field("released", B_TRANSLATE("This release:"), kMsgEdited);
	fGenre = Field("genre", B_TRANSLATE("Genre:"), kMsgEdited);
	fGenrePick = new BMenuField("genre pick", NULL, new GenreMenu(fGenre));
	fGenrePick->SetToolTip(B_TRANSLATE("Choose genres from the list. A ticked one is taken out "
		"again. You can also type your own, separated by semicolons."));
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
	// four digits is all the year needs, so its box is short and sits flush left under the
	// album's; the release date is YYYY-MM-DD and mustn't be cut off
	fYear->SetLabel("");
	fYear->SetExplicitMinSize(BSize(be_plain_font->Size() * 6, B_SIZE_UNSET));
	fYear->SetExplicitMaxSize(BSize(be_plain_font->Size() * 6, B_SIZE_UNSET));
	BStringView* yearLabel = new BStringView("year label", B_TRANSLATE("Year:"));
	yearLabel->SetExplicitAlignment(BAlignment(B_ALIGN_RIGHT, B_ALIGN_MIDDLE));
	fReleased->TextView()->SetExplicitMinSize(BSize(be_plain_font->Size() * 11, B_SIZE_UNSET));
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
	fCheckColumn = new CheckColumn(B_TRANSLATE("Rip"), em * 3);
	fTracks->AddColumn(fCheckColumn, kColumnRip);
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
		float lossless = be_plain_font->StringWidth("ALAC") + em * 3;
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
				? "ALAC" : FormatName(format), message);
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

		// a box with the format beside it; what it does is in the tooltip
		fEnabled[row] = new BCheckBox(kRowNames[row], "", new BMessage(kMsgOutputChanged));
		fEnabled[row]->SetToolTip(B_TRANSLATE_NOCOLLECT(kRowTitles[row]));
		fFormat[row]->SetToolTip(B_TRANSLATE_NOCOLLECT(kRowTitles[row]));
		fEnabled[row]->SetValue(fSettings.formats[_RowFormat(row)].enabled);
	}

	fWav = new BCheckBox("wav", B_TRANSLATE("WAV"), new BMessage(kMsgOutputChanged));
	fWav->SetValue(fSettings.formats[FORMAT_WAV].enabled);
	fWav->SetToolTip(B_TRANSLATE("Also saves each track as an uncompressed WAV file, in the "
		"WAV folder set in Preferences.\nTags go in the file; the audio is checked and a "
		"checksum of it is kept in an attribute."));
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
	fAnimation->SetTrayOwner(this);
	BGridLayout* rows = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING);
	BView* formats = new BView("formats", 0);
	formats->SetLayout(rows);
	BGroupView* imageRow = leftAligned({ fImage, imageNote });
	rows->AddView(imageRow, 0, 2, 3);
	rows->SetHorizontalSpacing(B_USE_SMALL_SPACING);
	// the whole-disc image is chosen in Preferences; its control only holds the choice
	formats->Hide();
	// what a rip saves: lossless, then lossy, each a box and a format, and the lossy quality
	BGroupView* formatRow = new BGroupView(B_HORIZONTAL, B_USE_SMALL_SPACING);
	formatRow->GroupLayout()->AddView(fEnabled[1]);
	formatRow->GroupLayout()->AddView(fFormat[1]);
	formatRow->GroupLayout()->AddItem(BSpaceLayoutItem::CreateHorizontalStrut(
		be_plain_font->Size()));
	formatRow->GroupLayout()->AddView(fEnabled[0]);
	formatRow->GroupLayout()->AddView(fFormat[0]);
	formatRow->GroupLayout()->AddView(fQuality);
	formatRow->GroupLayout()->AddItem(BSpaceLayoutItem::CreateHorizontalStrut(
		be_plain_font->Size()));
	formatRow->GroupLayout()->AddView(fWav);
	formatRow->GroupLayout()->AddItem(BSpaceLayoutItem::CreateGlue());
	fSummary = new SummaryView();

	fProgress = new BStatusBar("progress");
	fProgress->SetMaxValue(1);
	fProgress->SetBarHeight(em);
	fStatus = new WrappedText("");
	fStats = Label("stats", B_TRUNCATE_END);
	fStats->Hide();
	// live figures while a rip runs, under the status
	fLive = Label("live", B_TRUNCATE_END);
	fLive2 = Label("live2", B_TRUNCATE_END);
	fEject = new BCheckBox("eject", B_TRANSLATE("Eject when done"),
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
	BGroupView* held = new BGroupView(B_HORIZONTAL);
	held->GroupLayout()->AddView(fAutoRip);
	held->GroupLayout()->AddView(fStats);
	held->Hide();
	fRip = new BButton("rip", B_TRANSLATE("Rip"), new BMessage(kMsgRip));
	fStop = new BButton("stop", B_TRANSLATE("Stop"), new BMessage(kMsgStop));

	// the colour of the strip, a notice warmed a little from the panel colour
	const rgb_color warm = mix_color(ui_color(B_PANEL_BACKGROUND_COLOR),
		make_color(255, 190, 70), 60);

	fNotice = new BGroupView(B_HORIZONTAL, B_USE_SMALL_SPACING);
	fNotice->SetViewColor(mix_color(ui_color(B_PANEL_BACKGROUND_COLOR),
		make_color(255, 190, 70), 60));
	fNotice->GroupLayout()->SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_INSETS,
		B_USE_WINDOW_SPACING, B_USE_SMALL_INSETS);
	fNoticeText = new BStringView("notice text", "");
	fNoticeText->SetFont(be_bold_font);
	fNoticeText->SetTruncation(B_TRUNCATE_END);
	fNoticeText->SetExplicitMinSize(BSize(be_plain_font->StringWidth("W") * 10, B_SIZE_UNSET));
	fNoticeText->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fNoticeSub = new BStringView("notice sub", "");
	fNoticeSub->SetTruncation(B_TRUNCATE_END);
	fNoticeSub->SetExplicitMinSize(BSize(be_plain_font->StringWidth("W") * 10, B_SIZE_UNSET));
	fNoticeSub->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	BGroupView* noticeTexts = new BGroupView(B_VERTICAL, 0);
	noticeTexts->SetViewColor(warm);
	for (BStringView* line : { fNoticeText, fNoticeSub }) {
		line->SetViewColor(warm);
		line->SetLowColor(warm);
	}
	noticeTexts->AddChild(fNoticeText);
	noticeTexts->AddChild(fNoticeSub);
	fNotice->GroupLayout()->AddView(noticeTexts, 1.0f);
	for (int32 slot = 0; slot < 3; slot++) {
		BMessage* message = new BMessage(kMsgAdviceAction);
		message->AddInt32("slot", slot);
		fAdviceButton[slot] = new BButton("advice", "", message);
		fNotice->AddChild(fAdviceButton[slot]);
	}
	fAdviceMore = new BButton("advice more", B_TRANSLATE("More" B_UTF8_ELLIPSIS),
		new BMessage(kMsgBannerMore));
	fAdviceMore->SetToolTip(B_TRANSLATE("Mark this as a different copy of the disc, or forget "
		"what was learned."));
	TightenButton(fAdviceMore);
	fNotice->AddChild(fAdviceMore);
	BButton* close = new BButton("notice close", "\xE2\x9C\x95", new BMessage(kMsgNoticeClose));
	close->SetToolTip(B_TRANSLATE("Not now"));
	TightenButton(close);
	fNotice->AddChild(close);
	fNotice->Hide();

	// the strip that says this drive is having a hard time with the disc
	fStruggle = new BGroupView(B_HORIZONTAL, B_USE_SMALL_SPACING);
	fStruggle->SetViewColor(mix_color(ui_color(B_PANEL_BACKGROUND_COLOR),
		make_color(255, 190, 70), 60));
	fStruggle->GroupLayout()->SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_INSETS,
		B_USE_WINDOW_SPACING, B_USE_SMALL_INSETS);
	fStruggleText = new BStringView("struggle text", "");
	fStruggleText->SetFont(be_bold_font);
	fStruggleText->SetTruncation(B_TRUNCATE_END);
	fStruggleText->SetExplicitMinSize(BSize(be_plain_font->StringWidth("W") * 10, B_SIZE_UNSET));
	fStruggleText->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fStruggle->AddChild(fStruggleText);
	fStruggle->GroupLayout()->AddItem(BSpaceLayoutItem::CreateGlue());
	fStruggle->AddChild(new BButton("struggle stop", B_TRANSLATE("Stop and try another drive" B_UTF8_ELLIPSIS),
		new BMessage(kMsgStruggleAnother)));
	fStruggle->AddChild(new BButton("struggle keep", B_TRANSLATE("Keep trying"),
		new BMessage(kMsgStruggleKeep)));
	fStruggle->Hide();

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(fNotice)
		.Add(fStruggle)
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
							.Add(yearLabel, 0, 2)
							.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING, 1, 2)
								.Add(fYear)
								.AddGlue()
							.End()
							.AddTextControl(fReleased, 2, 2, B_ALIGN_RIGHT)
							.AddTextControl(fGenre, 0, 3, B_ALIGN_RIGHT, 1, 2)
							.Add(fGenrePick, 3, 3)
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
			.Add(held)
			.AddGroup(B_HORIZONTAL)
				// two lines of status, so the disc beside it has room to slide
				.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING, 5)
					// the status before and during a rip, the statistics after
					.Add(fStatus)
					.Add(fLive)
					.Add(fLive2)
					.AddGlue()
					.Add(formatRow)
				.End()
				.Add(fAnimation, 5)
			.End()
			.Add(fProgress)
			.AddGroup(B_HORIZONTAL)
				.Add(fEjectButton)
				.Add(fEject)
				.AddGlue()
				.Add(fCareful)
				.Add(fStop)
				.Add(fRip)
			.End()
		.End();

	// as wide as Rip at its widest, with Eject to match at the other end
	float width = 0;
	for (const char* label : { B_TRANSLATE("Rip again"), B_TRANSLATE("Ripping" B_UTF8_ELLIPSIS),
			B_TRANSLATE("⏏ Eject"), B_TRANSLATE("Rip whole album"),
			B_TRANSLATE("Rip 99 tracks") }) {
		width = std::max(width, fRip->StringWidth(label) + be_plain_font->Size() * 3);
	}
	for (BButton* button : { fRip, fEjectButton })
		button->SetExplicitSize(BSize(width, B_SIZE_UNSET));
}


void
DiscPanel::MessageReceived(BMessage* message)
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
				&& fRipThread < 0 && _AffectsChosenDrive(message, opcode)) {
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

		// asked for by hand: look it up afresh, setting aside what was saved
		case kMsgLookUpAgain:
			if (fRipThread < 0) {
				fSkipSaved = true;
				_Scan();
			}
			break;

		case kMsgForgetSaved:
			if (fRipThread < 0 && fSaved.valid) {
				ForgetSavedDisc(fDisc.id);
				fSaved = SavedDisc();
				fSkipSaved = true;
				_Scan();
			}
			break;

		case kMsgDiscFound:
		{
			Disc* disc = NULL;
			if (message->FindPointer("disc", (void**)&disc) != B_OK)
				break;
			if (message->GetInt32("generation", 0) == fScanGeneration) {
				if (message->GetInt32("status", B_ERROR) != B_OK) {
					_ClearDisc(_EmptyText());
				} else {
					fTray = TRAY_HAS_DISC;
					if (!fEjectedOutcome.IsEmpty()) {
						// a new disc starts afresh
						fEjectedOutcome = "";
						fProgress->SetTo(0);
						_ForgetDone();
					}
					// a disc that has just arrived, not one looked at again
					if (fDiscInserted && disc->id != fDisc.id) {
						_PauseAutoRip();
						fAutoGeneration = _AutoRipAllowed() ? fScanGeneration : 0;
						fPreferredAnswered = false;
					}
					fDiscInserted = false;
					// the last rip's figures stay until the next rip replaces them
					if (disc->id != fDisc.id) {
						fAnimation->Reset();
						fCDTextAsked = false;
						_ShowStats();
					}
					fDisc = *disc;
					fDiscDevice = dev_for_path(fDisc.mountPoint.String());
					fDriveName = fDisc.driveName;
					_SendPreferences();
					// a drive that's already turning reads without stalling early on
					_SpinUp();
					for (std::vector<Album>& source : fSources)
						source.clear();
					fSources[SOURCE_DISC].assign(1, fDisc.info);
					// Haiku's names for a disc of one or two tracks come from an ID that is little
					// but its length, so they are only a guess
					{
						bool named = false;
						for (const Track& track : fDisc.info.tracks)
							named = named || !track.title.IsEmpty();
						fSources[SOURCE_DISC][0].guess = named && fDisc.info.tracks.size() <= 2;
					}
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
					fSaved = SavedDisc();
					fSavedCover = "";
					fNewMatches = 0;
					for (int32& fresh : fNewBySource)
						fresh = 0;
					if (!fSkipSaved)
						_ApplySaved();
					fSkipSaved = false;
					_ShowRecordBanner();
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
			OpenOrInstallApp(kPantryApp);
			break;

		case kMsgOpenDumbwaiter:
			OpenOrInstallApp(kDumbwaiterApp);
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
		case kMsgGuideSection:
			if (!fShared.guide.IsValid()) {
				UserGuideWindow* window = new UserGuideWindow("CD Masher", "cdmasher");
				fShared.guide = BMessenger(window);
				window->Show();
			}
			{
				BMessage show(kMsgGuideShow);
				if (message->HasString("section"))
					show.AddString("section", message->GetString("section", ""));
				fShared.guide.SendMessage(&show);
			}
			break;

		case kMsgPreferences:
			_ShowPreferences();
			break;

		case kMsgDeskbar:
			TrayDeskbarToggle();
			break;

		case kMsgFirstRun:
		case kMsgSetup:
		{
			if (fShared.setup.IsValid())
				fShared.setup.SendMessage(B_QUIT_REQUESTED);
			SetupWindow* window = new SetupWindow(fShared.window);
			fShared.setup = BMessenger(window);
			window->Show();
			break;
		}

		case kMsgCoverSizes:
		{
			// the Artwork tab
			_ShowPreferences();
			BMessage show(kMsgPrefsShow);
			show.AddInt32("tab", 3);
			fShared.preferences.SendMessage(&show);
			break;
		}

		case kMsgSetupPrefs:
		{
			_ShowPreferences();
			BMessage show(kMsgPrefsShow);
			show.AddInt32("tab", message->GetInt32("tab", 0));
			// the Drive tab opens on the drive of the tab being looked at
			if (!Drive().IsEmpty())
				show.AddString("device", Drive());
			fShared.preferences.SendMessage(&show);
			break;
		}

		case kMsgPrefsBuilt:
			message->FindMessenger("window", &fShared.preferences);
			fShared.preferencesBuilding = false;
			if (fShared.preferencesWanted) {
				fShared.preferencesWanted = false;
				_ShowPreferences();
			}
			break;

		case kMsgSetupOneFolder:
			_ChooseLayoutFolder(kMsgOneFolderChosen, B_TRANSLATE("Use this folder"));
			break;

		case kMsgOneFolderChosen:
		{
			// every format saves into it; albums are told apart by their names and extensions
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK) {
				for (int32 format = 0; format < FORMAT_COUNT; format++) {
					if (format != FORMAT_IMAGE && format != FORMAT_WAV)
						_SetFolder(format, ref);
				}
			}
			break;
		}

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

		case kMsgLayoutFound:
		{
			std::vector<BString> folders;
			BString folder;
			for (int32 i = 0; message->FindString("folder", i, &folder) == B_OK; i++)
				folders.push_back(folder);
			if (folders.empty()) {
				fStatus->SetText("");
				(new BAlert("layout", B_TRANSLATE("No album folders there."),
					B_TRANSLATE("OK")))->Go(NULL);
				break;
			}
			BString text;
			text.SetToFormat(B_TRANSLATE("Album folders: %d.\nThose that already have a "
				"layout, which will be replaced: %d.\n\nFolders that aren't albums aren't "
				"changed. Close their Tracker windows first, or Tracker will save the old "
				"layout again."), (int)folders.size(), (int)message->GetInt32("custom", 0));
			BAlert* alert = new BAlert("layout", text, B_TRANSLATE("Cancel"),
				B_TRANSLATE("Apply"));
			alert->SetShortcut(0, B_ESCAPE);
			fStatus->SetText("");
			if (alert->Go() != 1)
				break;
			fStatus->SetText(B_TRANSLATE("Giving the album folders their layout" B_UTF8_ELLIPSIS));
			StartThread(LayoutThread, "apply layout", new LayoutRequest{ BMessenger(this), "",
				folders, fSettings.layout, true });
			break;
		}

		case kMsgLayoutApplied:
		{
			const int32 count = message->GetInt32("count", 0);
			const int32 failed = message->GetInt32("failed", 0);
			BString text;
			text.SetToFormat(B_TRANSLATE("Layouts set: %d, failed: %d."), (int)(count - failed),
				(int)failed);
			fStatus->SetText(text);
			break;
		}

		case kMsgLibraryChecked:
			if (message->GetString("key", "") == fLibraryKey
					&& message->GetInt32("generation", 0) == fScanGeneration && fRipThread < 0
					&& !fRipDone) {
				// what the library holds of each format, and which of it verified
				std::map<std::string, std::set<int32> > have, good;
				BString extension;
				for (int32 i = 0; message->FindString("extension", i, &extension) == B_OK; i++) {
					int32 number;
					for (int32 k = 0; message->FindInt32(BString("have:") << extension, k, &number)
							== B_OK; k++)
						have[extension.String()].insert(number);
					for (int32 k = 0; message->FindInt32(BString("good:") << extension, k, &number)
							== B_OK; k++)
						good[extension.String()].insert(number);
				}
				std::set<int32> numbers;
				for (const Track& track : fAlbum.tracks) {
					if (track.number >= fDisc.firstTrack)
						numbers.insert(track.number);
				}
				// the formats ticked in the main window; with none ticked, whatever is there
				std::vector<std::pair<std::string, BString> > wanted;
				for (int32 row = 0; row < 2; row++) {
					if (fEnabled[row]->Value() == B_CONTROL_ON) {
						const Format format = _RowFormat(row);
						wanted.push_back({ Extension(format), FormatName(format) });
					}
				}
				if (wanted.empty()) {
					for (const auto& entry : have)
						wanted.push_back({ entry.first, BString(entry.first.c_str()) });
				}
				fLibraryHave.clear();
				fLibraryGood.clear();
				for (const auto& entry : have)
					fLibraryHave.insert(entry.second.begin(), entry.second.end());
				fLibraryChecked = true;
				fLibraryMissingFormats = 0;
				fLibraryMissingNames = "";
				fLibrarySummary = "";
				fLibraryFolder = message->GetString("folder", "");
				if (!fLibraryHave.empty()) {
					// a track is good only when it is there and verified in every format wanted
					for (int32 track : numbers) {
						bool all = true;
						for (const auto& format : wanted)
							all = all && good[format.first].count(track) > 0;
						if (all)
							fLibraryGood.insert(track);
					}
					bool complete = true;
					for (const auto& format : wanted) {
						const size_t there = have[format.first].size();
						const size_t vouched = good[format.first].size();
						complete = complete && there >= numbers.size() && vouched >= numbers.size();
						if (there == 0) {
							fLibraryMissingFormats++;
							fLibraryMissingNames << (fLibraryMissingNames.IsEmpty() ? "" : ", ")
								<< format.second;
						}
						BString part;
						part.SetToFormat(B_TRANSLATE("%s: %d of %d, %d verified"),
							format.second.String(), (int)there, (int)numbers.size(),
							(int)vouched);
						fLibrarySummary << (fLibrarySummary.IsEmpty() ? "" : "  \xC2\xB7  ")
							<< part;
					}
					fLibraryVerified = complete && !numbers.empty();
					if (!fLibraryFolder.IsEmpty()) {
						fLibrarySummary << (fLibrarySummary.IsEmpty() ? "" : "  \xC2\xB7  ")
							<< fLibraryFolder;
					}
				}
				_UpdateAdvice(false);
			}
			break;

		case kMsgSearchByName:
		{
			// the menu marked this item as if it were a source: mark the real one again
			_UpdateSources();
			if (fRipThread >= 0 || fAlbum.tracks.empty())
				break;
			// the names to start from are only the ones the person typed
			BString artist = fEdited ? fAlbum.artist : BString();
			BString title = fEdited ? fAlbum.title : BString();
			int32 count = 0;
			std::vector<bigtime_t> lengths;
			for (const Track& track : fDisc.info.tracks) {
				if (track.number < fDisc.firstTrack)
					continue;
				count++;
				lengths.push_back(track.length);
			}
			(new NameSearchWindow(BMessenger(this), artist, title, count, lengths,
				fSettings.useDiscogs && DiscogsReady()))->Show();
			break;
		}

		case kMsgNameChosen:
		{
			BString release;
			if (message->FindString("release", &release) != B_OK || fRipThread >= 0)
				break;
			fStatus->SetText(B_TRANSLATE("Loading that release" B_UTF8_ELLIPSIS));
			ReleaseRequest* request = new ReleaseRequest{ BMessenger(this), fScanGeneration,
				fDisc, release };
			StartThread(ReleaseThread, "chosen release", request);
			break;
		}

		case kMsgReleaseLoaded:
		{
			Album* album = NULL;
			message->FindPointer("album", (void**)&album);
			const status_t status = message->GetInt32("status", B_ERROR);
			if (album != NULL && status == B_OK
					&& message->GetInt32("generation", 0) == fScanGeneration
					&& fRipThread < 0) {
				const bool fromDiscogs = album->releaseID.FindFirst("discogs:") == 0;
				const int source = fromDiscogs ? SOURCE_DISCOGS : SOURCE_MUSICBRAINZ;
				std::vector<Album>& list = fSources[source];
				// the guesses made from the disc's length are what the person has just replaced
				for (size_t i = 0; i < list.size();) {
					if (list[i].releaseID == album->releaseID || list[i].guess)
						list.erase(list.begin() + i);
					else
						i++;
				}
				list.insert(list.begin(), *album);
				if (!fromDiscogs) {
					fSettings.SetChosenRelease(fDisc.id, album->releaseID);
					_SaveSettings();
				}
				if (!fromDiscogs && album->hasCover) {
					BString label("MusicBrainz: ");
					label << album->title;
					fCaaCovers.insert(fCaaCovers.begin(), { album->releaseID, label, 0 });
				}
				fSourcePicked = true;
				fCoverPinned = false;
				fEdited = false;
				_ShowSource(source);
				_RebuildCovers();
				_ChooseDefaultCover();
				_FindMoreCovers();
				fStatus->SetText(B_TRANSLATE("Ready."));
			} else if (album != NULL && status == B_NOT_ALLOWED) {
				fStatus->SetText(B_TRANSLATE("Discogs needs its token first: see Preferences."));
			} else if (album != NULL && status == B_IO_ERROR) {
				fStatus->SetText(B_TRANSLATE("Couldn't reach the service for that release."));
			} else if (album != NULL && status == B_ENTRY_NOT_FOUND) {
				fStatus->SetText(B_TRANSLATE("There is no release with that ID."));
			} else if (album != NULL && status != B_OK) {
				fStatus->SetText(B_TRANSLATE("That release doesn't fit this disc: its track "
					"count is different."));
			}
			delete album;
			break;
		}

		case kMsgCoverMeasured:
			fCoverProbing = false;
			if (message->GetInt32("generation", 0) == fScanGeneration) {
				_RebuildCovers();
				if (fRipThread < 0)
					_ChooseDefaultCover();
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
			if (source == SOURCE_CDTEXT && !fCDTextAsked && fSources[source].empty()
					&& fRipThread < 0 && !fDisc.device.IsEmpty()) {
				_ReadCDText();
				_UpdateSources();
				break;
			}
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

		case kMsgPickGenre:
		{
			// a ticked genre is taken out, another is added with its parent
			const std::string picked = message->GetString("genre", "");
			GenreList list = GenreList::Make(UserGenres());
			std::vector<std::string> now = GenreList::Split(fGenre->Text());
			auto found = std::find(now.begin(), now.end(), picked);
			if (found != now.end())
				now.erase(found);
			else {
				now.push_back(picked);
				for (const GenreEntry& entry : list.All()) {
					if (entry.name == picked && !entry.parent.empty()
							&& std::find(now.begin(), now.end(), entry.parent) == now.end())
						now.push_back(entry.parent);
				}
			}
			fGenre->SetText(GenreList::Join(now).c_str());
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

		case kMsgArtistSettled:
			_ApplyArtistChange();
			break;

		case kMsgSubstitute:
		{
			const int32 index = message->GetInt32("index", -1);
			if (fRipThread >= 0 || index < 0 || index >= (int32)fAlbum.tracks.size())
				break;
			const Track& track = fAlbum.tracks[index];
			if (track.recordingID.IsEmpty()) {
				(new BAlert("substitute", B_TRANSLATE("MusicBrainz doesn't say which recording "
					"this track is, so there's nothing to look for in your library."),
					B_TRANSLATE("OK")))->Go(NULL);
				break;
			}
			{
				static bool asked = false;
				entry_ref folder;
				index_info info;
				if (!asked && BEntry(fSettings.formats[FORMAT_FLAC].folder.String(), true)
						.GetRef(&folder) == B_OK
						&& fs_stat_index(folder.device, "MusicBrainz:RecordingID", &info) != 0) {
					asked = true;
					BAlert* alert = new BAlert("indexes", B_TRANSLATE("Looking for the same "
						"recording on your other albums would be much faster with the "
						"MusicBrainz indexes, which this drive doesn't have yet. Open the "
						"indexes window to add them?"), B_TRANSLATE("Not now"),
						B_TRANSLATE("Open indexes"));
					alert->SetShortcut(0, B_ESCAPE);
					if (alert->Go() == 1) {
						Window()->PostMessage(kMsgLibrary);
						break;
					}
				}
			}
			const std::vector<SubstituteSource> sources = FindSubstituteSources(
				track.recordingID, track.title, fAlbum.releaseID, fDisc.id);
			if (sources.empty()) {
				// not ripped yet: say where it is, so that disc can be ripped
				struct Ask {
					BMessenger	target;
					BString		recordingID;
					BString		title;
				};
				StartThread([](void* data) -> int32 {
					Ask* ask = static_cast<Ask*>(data);
					std::vector<BString> releases;
					BMessage found('sbRl');
					found.AddString("title", ask->title);
					if (FindReleasesOfRecording(ask->recordingID, releases) == B_OK) {
						for (const BString& release : releases)
							found.AddString("release", release);
					}
					ask->target.SendMessage(&found);
					delete ask;
					return 0;
				}, "releases of a recording", new Ask{ BMessenger(this), track.recordingID,
					track.title });
				fStatus->SetFont(be_plain_font);
				fStatus->SetText(B_TRANSLATE("Looking for other releases of this recording"
					B_UTF8_ELLIPSIS));
				break;
			}
			const SubstituteSource& best = sources[0];
			fSubIndex = index;
			fSubPath = best.path;
			fSubDescription = best.album;
			fSubDescription << ", " << B_TRANSLATE("verified by ") << best.vouchedBy;
			BString text;
			text.SetToFormat(B_TRANSLATE("%s is also on %s, which you have ripped. That copy "
				"verified (%s, %d). It is the same recording, but may be a different master "
				"or length, so it isn't this release's own audio.\n\nReplace this track's "
				"files with it? The new files get this album's tags and are marked "
				"\"Substituted\"."), track.title.String(), best.album.String(),
				best.vouchedBy.String(), (int)best.confidence);
			BAlert* alert = new BAlert("substitute", text, B_TRANSLATE("Cancel"),
				B_TRANSLATE("Replace"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			alert->Go(new BInvoker(new BMessage(kMsgSubstituteAnswer), BMessenger(this)));
			break;
		}

		case kMsgSubstituteAnswer:
			if (message->GetInt32("which", 0) == 1)
				_StartSubstitute();
			break;

		case kMsgSubstituteReleases:
		{
			BString text;
			const BString title = message->GetString("title", "");
			BString release;
			if (message->FindString("release", &release) != B_OK) {
				text.SetToFormat(B_TRANSLATE("%s isn't in your library from another release, "
					"and MusicBrainz lists no other."), title.String());
			} else {
				text.SetToFormat(B_TRANSLATE("%s isn't in your library from another release. "
					"It is on:"), title.String());
				for (int32 i = 0; message->FindString("release", i, &release) == B_OK && i < 8;
						i++)
					text << "\n  " << release;
				text << "\n\n" << B_TRANSLATE("Rip one of those discs, then try again.");
			}
			fStatus->SetText("");
			(new BAlert("substitute", text, B_TRANSLATE("OK")))->Go(NULL);
			break;
		}

		case kMsgBannerTry:
		{
			std::set<int32> indices;
			for (const TrackRecord& record : fBannerRecords) {
				for (size_t t = 0; t < fAlbum.tracks.size(); t++) {
					if (fAlbum.tracks[t].number == record.trackNumber)
						indices.insert(t);
				}
			}
			// 0: read them plainly and, if that doesn't settle them, carefully and then by Recover;
			// 1: carefully only; 2: Recover at once
			const int32 mode = message->GetInt32("mode", 0);
			_HideRecordBanner();
			if (indices.empty() || fRipThread >= 0)
				break;
			std::vector<bool> chosen(fAlbum.tracks.size(), false);
			for (int32 index : indices)
				chosen[index] = true;
			_ChooseTracks(chosen, false);
			fAgain = indices;
			fPlainNext = mode == 0;
			fRecoveryChain = mode == 0;
			fChainDriveHadRead = _DriveHasRead();
			fRecoverNext = mode == 2;
			PostMessage(kMsgRipAgain);
			break;
		}

		case kMsgBannerCopy:
		{
			// another physical disc: its damage is its own, but what the others read still counts
			for (TrackRecord record : fBannerRecords) {
				record.copy++;
				record.updated = time(NULL);
				SaveRecord(record);
			}
			// rips just those tracks: one that verifies replaces the uncertain file, and one
			// that doesn't is combined with what was read before
			PostMessage(kMsgBannerTry);
			break;
		}

		case kMsgLibraryAnswer:
		{
			const int32 which = message->GetInt32("which", 0);
			if (which == 1) {
				fLibraryDecided = true;
				PostMessage(kMsgRip);
			} else {
				fSessionDecided = false;
				if (which == 2)
					_RipLibraryGaps();
				else
					_ShowRecordBanner();
			}
			break;
		}

		case kMsgReportAnswered:
		{
			BMessage show(kMsgMonitorPick);
			show.AddString("device", fDriveChoice);
			if (Window() != NULL)
				Window()->PostMessage(&show);
			break;
		}

		case kMsgSessionAnswer:
		{
			const int32 which = message->GetInt32("which", 0);
			if (which == 1) {
				// the library question would only repeat this one
				fSessionDecided = true;
				fLibraryDecided = true;
				PostMessage(kMsgRip);
			} else if (which == 2) {
				// the tracks that didn't verify, read here too and combined with the others
				std::vector<bool> chosen(fAlbum.tracks.size(), false);
				for (int32 index : fSessionTracks) {
					if (index >= 0 && index < (int32)chosen.size())
						chosen[index] = true;
				}
				_ChooseTracks(chosen, false);
				// a plain read first, verified; careful reading and then Recover only for
				// what still fails
				fAgain = fSessionTracks;
				fPlainNext = true;
				fRecoveryChain = true;
				fChainDriveHadRead = _DriveHasRead();
				fRecoverNext = false;
				PostMessage(kMsgRipAgain);
			} else
				_ShowRecordBanner();
			break;
		}

		case kMsgAdviceAction:
		{
			const int32 slot = message->GetInt32("slot", -1);
			if (slot < 0 || slot >= (int32)fAdviceActions.size())
				break;
			switch (fAdviceActions[slot]) {
				case ACTION_TRY_HERE:
					PostMessage(kMsgBannerTry);
					break;
				case ACTION_TRY_CAREFUL_HERE:
				{
					BMessage careful(kMsgBannerTry);
					careful.AddInt32("mode", 1);
					PostMessage(&careful);
					break;
				}
				case ACTION_CHECK_CAREFUL:
					_HideNotice();
					fAgain.clear();
					fAgain.insert(fRipped.begin(), fRipped.end());
					fRecoverNext = false;
					PostMessage(kMsgRipAgain);
					break;
				case ACTION_ANOTHER_DRIVE:
					_ShowDriveMenu();
					break;
				case ACTION_SHOW_FOLDER:
				{
					BString folder = fLibraryFolder;
					if (folder.IsEmpty() && !fBannerRecords.empty()
							&& !fBannerRecords[0].files.empty()) {
						BPath parent;
						if (BPath(fBannerRecords[0].files[0].second.String()).GetParent(&parent)
								== B_OK)
							folder = parent.Path();
					}
					entry_ref ref;
					if (!folder.IsEmpty() && get_ref_for_path(folder.String(), &ref) == B_OK)
						be_roster->Launch(&ref);
					break;
				}
				case ACTION_RIP_MISSING:
				case ACTION_RIP_UNVERIFIED:
					_RipLibraryGaps();
					break;
				case ACTION_RIP_FORMAT:
				case ACTION_RIP_WHOLE:
					_HideNotice();
					fLibraryDecided = true;
					fSessionDecided = true;
					PostMessage(kMsgRip);
					break;
				case ACTION_REDO_PROBLEM:
					// after Stop, the first choice is the problem tracks; otherwise the second
					_HideNotice();
					_RipAlertAnswered(fAsk.canceled && !fAsk.canRetry ? 1 : 2);
					break;
				case ACTION_RECOVER:
					if (fAdviceAfterRip) {
						_HideNotice();
						_RipAlertAnswered(1);
					} else {
						BMessage recover(kMsgBannerTry);
						recover.AddInt32("mode", 2);
						PostMessage(&recover);
					}
					break;
				case ACTION_RETRY_ENCODES:
					_HideNotice();
					PostMessage(kMsgRetryEncodes);
					break;
			}
			break;
		}

		case kMsgNoticeClose:
		{
			// closing what a rip's end said counts as "not now": the disc may go out as set
			const bool afterRip = fAdviceAfterRip;
			_HideNotice();
			if (afterRip)
				_RipAlertAnswered(0);
			break;
		}

		case kMsgBannerMore:
		{
			BPopUpMenu* menu = new BPopUpMenu("more", false, false);
			menu->AddItem(new BMenuItem(B_TRANSLATE("This is a different copy of the disc"),
				new BMessage(kMsgBannerCopy)));
			menu->AddItem(new BMenuItem(B_TRANSLATE("Forget what was learned"),
				new BMessage(kMsgBannerForget)));
			menu->SetTargetForItems(this);
			BPoint where;
			uint32 buttons;
			GetMouse(&where, &buttons, false);
			ConvertToScreen(&where);
			menu->Go(where, true, true, true);
			break;
		}

		case kMsgSendDisc:
		{
			DiscPanel* panel = NULL;
			if (message->FindPointer("panel", (void**)&panel) != B_OK || panel == NULL)
				break;
			// the panel may be gone by the time the choice is made
			bool known = false;
			for (DiscPanel* candidate : *fShared.panels)
				known = known || candidate == panel;
			if (!known || panel->Ripping() || fRipThread >= 0)
				break;
			SendDiscAway();
			if (panel->Tray() != TRAY_OPENED)
				panel->Window()->PostMessage(kMsgEjectDisc, panel);
			BMessage show(kMsgMonitorPick);
			show.AddString("device", panel->Drive());
			fShared.window.SendMessage(&show);
			break;
		}

		case kMsgBannerForget:
		{
			BAlert* alert = new BAlert("forget", B_TRANSLATE("Forget what was learned about "
				"these tracks? The ripped files are not touched."), B_TRANSLATE("Cancel"),
				B_TRANSLATE("Forget"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() == 1) {
				for (const TrackRecord& record : fBannerRecords)
					RemoveRecord(record.discID, record.trackNumber);
				_HideRecordBanner();
			}
			break;
		}

		case kMsgOffsetAnswer:
			if (message->GetInt32("which", 0) == 1 && !fDriveModel.IsEmpty()) {
				BMessage offset(kMsgDriveOffset);
				offset.AddString("drive", fDriveModel);
				offset.AddInt32("offset", fRipOffset + fOffsetHint);
				offset.AddString("source", "from AccurateRip's records for this disc");
				fShared.window.SendMessage(&offset);
			}
			break;

		case kMsgMergeAnswer:
			fMergeAsking = false;
			if (message->GetInt32("which", 0) == 1 && !fMergeIndices.empty()) {
				// only these tracks are read, and the list shows it
				std::vector<bool> chosen(fAlbum.tracks.size(), false);
				for (int32 index : fMergeIndices)
					chosen[index] = true;
				_ChooseTracks(chosen, false);
				fAgain = fMergeIndices;
				fRecoverNext = true;
				PostMessage(kMsgRipAgain);
			}
			break;

		case kMsgRipAlertAnswer:
			_RipAlertAnswered(message->GetInt32("which", 0));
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
			if (index >= 0 && fRipThread < 0)
				_ClickTrack(index, 0);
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
					_ClickTrack(i, message->GetInt32("modifiers", 0));
					break;
				}
			}
			break;
		}

		case kMsgTrackOnly:
		case kMsgTrackAllBut:
		{
			if (fRipThread >= 0)
				break;
			_ForgetDone();
			const int32 index = message->GetInt32("index", -1);
			std::vector<bool> chosen(fAlbum.tracks.size(), message->what == kMsgTrackAllBut);
			if (index < 0 || index >= (int32)chosen.size())
				break;
			chosen[index] = message->what == kMsgTrackOnly;
			// all but the only track is nothing, which is the default
			_ChooseTracks(chosen, fAlbum.tracks.size() == 1 && message->what == kMsgTrackAllBut);
			break;
		}

		case kMsgSelectAllTracks:
			SelectAllTracks();
			break;

		case kMsgRecoverTrack:
		{
			// read it again and again, together with what other drives saw of it
			const int32 index = message->GetInt32("index", -1);
			if (fRipThread >= 0 || index < 0 || index >= (int32)fAlbum.tracks.size())
				break;
			std::vector<bool> chosen(fAlbum.tracks.size(), false);
			chosen[index] = true;
			_ChooseTracks(chosen, false);
			fAgain.clear();
			fAgain.insert(index);
			fRecoverNext = true;
			PostMessage(kMsgRipAgain);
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

		case kMsgStruggleStop:
		{
			// a stalled read never returns to see the cancel, so the disc is ejected at once:
			// that is what makes the read give up
			if (fStruggle != NULL && !fStruggle->IsHidden(fStruggle))
				fStruggle->Hide();
			fCancel = true;
			fShared.sentAway = fDisc.id;
			fShared.sentFrom = fDriveChoice;
			fStatus->SetText(B_TRANSLATE("Stopping and ejecting" B_UTF8_ELLIPSIS));
			StartThread(EjectThread, "eject disc", new EjectRequest{ fDisc, BMessenger(this) });
			break;
		}

		case kMsgStruggleAnother:
			// the disc has to come out whichever way: choose where it goes next
			_ShowDriveMenu(kMsgStruggleSend, true);
			break;

		case kMsgStruggleSend:
		{
			DiscPanel* panel = NULL;
			if (message->FindPointer("panel", (void**)&panel) != B_OK || panel == NULL)
				break;
			bool known = false;
			for (DiscPanel* candidate : *fShared.panels)
				known = known || candidate == panel;
			if (!known || panel->Ripping())
				break;
			// stop and eject this one, open the other drive's tray and show its tab
			PostMessage(kMsgStruggleStop);
			if (panel->Tray() != TRAY_OPENED)
				panel->Window()->PostMessage(kMsgEjectDisc, panel);
			BMessage show(kMsgMonitorPick);
			show.AddString("device", panel->Drive());
			fShared.window.SendMessage(&show);
			break;
		}

		case kMsgStruggleKeep:
			fStruggleDismissed = true;
			if (fStruggle != NULL && !fStruggle->IsHidden(fStruggle))
				fStruggle->Hide();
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
				fLastProgress = system_time();
				fStalled = false;
				fLastSummary = message->GetString("summary", "");
				fStatus->SetText(fChainNote.IsEmpty() ? fLastSummary
					: BString(fChainNote) << "  \xC2\xB7  " << fLastSummary);
				fStatus->SetToolTip((const char*)NULL);
				fReadSpeed = message->GetDouble("read speed", 0);
				fEncodeSpeed = message->GetDouble("encode speed", 0);
				fEncodeFormat = message->GetInt32("encode format", -1);
				fReadingNow = message->GetDouble("reading now", 0);
				fReadPart = std::min(1.0f, std::max(0.0f, message->GetFloat("read part", 0)));
				fReadingIndex = message->GetInt32("reading index", -1);
				fReadingDone = message->GetBool("reading done", false);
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

		case kMsgTrayRefused:
			fSettings.SetCanCloseTray(message->GetString("name", ""), false);
			fCanClose = false;
			_SaveSettings();
			_UpdateControls();
			break;

		case kMsgDriveName:
		{
			BString drive = message->GetString("drive", "");
			BString label = message->GetString("label", "");
			fSettings.driveNames.RemoveName(drive.String());
			if (!label.IsEmpty())
				fSettings.driveNames.AddString(drive.String(), label);
			_SaveSettings();
			break;
		}

		case kMsgDriveSpeed:
		{
			BString drive = message->GetString("drive", "");
			fSettings.SetSpeed(drive, message->GetInt32("speed", 0));
			BString calibration;
			if (message->FindString("calibration", &calibration) == B_OK) {
				fSettings.driveCalibration.RemoveName(drive.String());
				fSettings.driveCalibration.AddString(drive.String(), calibration);
			}
			_SaveSettings();
			break;
		}

		case kMsgDriveOptions:
		{
			BString drive = message->GetString("drive", "");
			if (!drive.IsEmpty()) {
				fSettings.SetWarmUp(drive, message->GetBool("warm up", false));
				bool eject;
				if (message->FindBool("eject", &eject) == B_OK) {
					fSettings.SetEject(drive, eject);
					if (drive == fDriveModel)
						fEject->SetValue(eject);
				}
			}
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
				fSettings.carefulRead = value;
				_SaveSettings();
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
			if (message->FindBool("replay gain", &value) == B_OK)
				fSettings.replayGain = value;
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
			if (message->FindBool("recheck unverified", &value) == B_OK)
				fSettings.recheckUnverified = value;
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
			if (message->FindBool("use genre list", &value) == B_OK)
				SaveUseGenreList(value);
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
				BView::MessageReceived(message);
			break;

		case kMsgPrefsCTDBRepair:
			fSettings.repairCTDB = message->GetInt32("be:value", 0) != 0;
			_SaveSettings();
			break;

		case kMsgPrefsRecheck:
			fSettings.recheckUnverified = message->GetInt32("be:value", 0) != 0;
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

		case kMsgPrefsReplayGain:
			fSettings.replayGain = message->GetInt32("be:value", 0) != 0;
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
			} else {
				// the tray is out now; the window finds out for itself a little later
				fTray = TRAY_OPENED;
				_UpdateControls();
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
			// a pass that follows another says why
			if (fRipThread >= 0 && !fChainHead.IsEmpty())
				_ShowChainBanner();
			// whether or not it started, the next Rip is an ordinary one
			fAgain.clear();
			fRecoverNext = false;
			fPlainNext = false;
			if (fRipThread < 0)
				fRecoveryChain = false;
			break;

		case kMsgClock:
			if (fRipThread >= 0) {
				fRipTime = system_time() - fRipStarted;
				_ShowStats();
				// nothing has moved for a minute and a half: say so, and that Stop is there
				// reading far slower than a drive should, for most of a minute: another drive may
				// do better with this disc
				if (fReadingDone || fReadingNow >= 0.3 * 44100 * 4)
					fSlowSince = 0;
				else if (fSlowSince == 0)
					fSlowSince = system_time();
				// once up, the strip stays until the drive has read well for half a minute: a
				// burst of speed from a drive that is struggling doesn't mean it has recovered
				if (fReadingDone || fReadingNow >= 1.0 * 44100 * 4) {
					if (fFastSince == 0)
						fFastSince = system_time();
				} else
					fFastSince = 0;
				if (!fStruggleDismissed && !fRipRecovering && fSlowSince != 0
						&& system_time() - fSlowSince > 45000000 && !fCancel
						&& fStruggle != NULL && fStruggle->IsHidden(fStruggle)) {
					BString text;
					text.SetToFormat(B_TRANSLATE("This drive is having a hard time with this disc "
						"(reading at %.1f\xc3\x97). Another drive may do better."),
						fReadingNow / (44100 * 4));
					fStruggleText->SetText(text);
					if (!fChainHead.IsEmpty())
						_HideNotice();
					fStruggle->Show();
					// the tab may be behind another, or the window hidden: a notification
					// brings you to it
					if (!fSelected || Window() == NULL || !Window()->IsActive()) {
						BString drive = fNickname.IsEmpty() ? fDriveModel : fNickname;
						BNotification notification(B_IMPORTANT_NOTIFICATION);
						notification.SetGroup("CD Masher");
						notification.SetMessageID(BString("struggle ") << fDriveChoice);
						notification.SetTitle(BString(drive) << B_TRANSLATE(" is struggling"));
						notification.SetContent(BString(fAlbum.title) << ": " << text
							<< " " << B_TRANSLATE("Click to open its tab."));
						notification.SetOnClickApp("application/x-vnd.OJDorson-CDMasher");
						notification.AddOnClickArg("--show-drive");
						notification.AddOnClickArg(fDriveChoice);
						notification.Send();
					}
				} else if ((fRipRecovering || (fFastSince != 0
						&& system_time() - fFastSince > 30000000)) && fStruggle != NULL
						&& !fStruggle->IsHidden(fStruggle))
					fStruggle->Hide();
				const bigtime_t quiet = system_time() - fLastProgress;
				if (quiet > 90000000 && !fCancel) {
					fStalled = true;
					BString text;
					text.SetToFormat(B_TRANSLATE("Nothing has happened for %d minutes: the drive "
						"may have stopped responding. Stop ends the rip."), (int)(quiet / 60000000));
					fStatus->SetFont(be_plain_font);
					fStatus->SetText(text);
				}
			}
			break;

		case kMsgRipFinished:
			_RipFinished(message);
			break;

		case B_ABOUT_REQUESTED:
			_ShowAbout();
			break;

		default:
			BView::MessageReceived(message);
	}
}


bool
DiscPanel::PrepareToQuit()
{
	if (fRipThread >= 0) {
		BAlert* alert = new BAlert("quit",
			B_TRANSLATE("A rip is in progress. Stop it and quit?"),
			B_TRANSLATE("Keep ripping"), B_TRANSLATE("Stop and quit"));
		alert->SetShortcut(0, B_ESCAPE);
		// Enter must not end the rip
		alert->SetDefaultButton(alert->ButtonAt(0));
		if (alert->Go() == 0)
			return false;
		fCancel = true;
		status_t result;
		wait_for_thread(fRipThread, &result);
	}
	ForgetRetainedEncodes(fDisc.device);
	fSettings.frame = Window()->Frame();
	_SaveSettings();
	fTrackWindow->Dismiss();
	return true;
}


void
DiscPanel::_ShowAbout()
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
DiscPanel::NoteActivity(BMessage* message)
{
	if ((message->what == B_MOUSE_DOWN || message->what == B_KEY_DOWN)
		&& (fAutoGeneration != 0 || fCountdownClock != NULL)) {
		bool counting = fCountdownClock != NULL;
		_PauseAutoRip();
		if (counting)
			fStatus->SetText(B_TRANSLATE("Automatic rip paused. Click Rip when you're ready."));
	}
}


void
DiscPanel::_StartCountdown()
{
	if (!_AutoRipAllowed() || fRipThread >= 0 || fAlbum.tracks.empty() || fEdited
		|| (fSourcePicked && !fSaved.valid))
		return;
	// the library already has it, all verified: nothing to do unless it is asked for
	if (fLibraryVerified) {
		fStatus->SetText(B_TRANSLATE("Already in your library and verified, so it won't rip "
			"by itself. Click Rip to rip it again."));
		return;
	}
	// without a match the files would be badly named, and a guess isn't a match
	if (fSource == SOURCE_DISC || fAlbum.guess) {
		fStatus->SetText(fAlbum.guess
			? B_TRANSLATE("Only a guess matches this disc, so it won't rip by itself. Check "
				"the details, or use Source > Search by name, then click Rip.")
			: B_TRANSLATE("No match found, so this disc won't rip by itself. "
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
DiscPanel::_CountDown()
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
	// a stack of discs isn't stopped to be asked about earlier tries or what the library holds
	fSessionDecided = true;
	fLibraryDecided = true;
	_StartRip();
}


void
DiscPanel::_PauseAutoRip()
{
	fAutoGeneration = 0;
	delete fCountdownClock;
	fCountdownClock = NULL;
}


void
DiscPanel::_SpinUp()
{
	if (fRipThread < 0 && !fDisc.device.IsEmpty())
		StartThread(SpinUpThread, "spin up", new BString(fDisc.device));
}


// ---- one rip at a time per controller that holds the music disk
//
// Haiku's AHCI driver lets a controller have a single command in flight, so two drives reading
// on the controller that also holds the disk the files are saved to can starve that disk of
// writes: every encode waits on it and nothing finishes. Rips whose drive shares a controller
// with an output disk therefore take turns; others run together.

static std::mutex sBusLock;
static std::map<int, BString> sBusOwner;


// "/dev/disk/scsi/0/2/0/raw" or "/dev/disk/scsi/0/0/0/0" is on bus 0; anything else on none
static int
BusOf(const BString& path)
{
	int32 at = path.FindFirst("/scsi/");
	if (at < 0)
		return -1;
	return atoi(path.String() + at + 6);
}


bool
ControllerHeldByRip(const BString& device)
{
	const int bus = BusOf(device);
	if (bus < 0)
		return false;
	std::lock_guard<std::mutex> lock(sBusLock);
	auto owner = sBusOwner.find(bus);
	return owner != sBusOwner.end() && owner->second != device;
}


static bool
TakeBus(int bus, const BString& device)
{
	std::lock_guard<std::mutex> lock(sBusLock);
	auto owner = sBusOwner.find(bus);
	if (owner != sBusOwner.end() && owner->second != device)
		return false;
	sBusOwner[bus] = device;
	return true;
}


static void
FreeBus(int bus, const BString& device)
{
	std::lock_guard<std::mutex> lock(sBusLock);
	auto owner = sBusOwner.find(bus);
	if (owner != sBusOwner.end() && owner->second == device)
		sBusOwner.erase(owner);
}


static bool
IsMountedDisc(const BString& device)
{
	for (const auto& disc : MountedDiscs()) {
		if (disc.first == device)
			return true;
	}
	return false;
}


// A disc that is in a drive but that Haiku's disk device manager never took note of (seen with
// seven discs put in at once: the drive says the disc is there, the manager still says "no
// media", and asking it to mount finds nothing). A tray moved out and back makes Haiku see the
// disc arrive, as a hand on the tray would. Only audio discs, and only drives that close their
// own tray: the other kinds are left to a hand. True once the disc is mounted.
static bool
HealUnmountedDisc(const BString& device, bool canClose)
{
	MountAudioCD();
	if (IsMountedDisc(device))
		return true;
	if (!canClose || !DiscIsAudio(device.String()) || DriveClaimed(device))
		return false;
	// Haiku sometimes still misses the disc the first time round, so the tray stays out a little
	// longer on each go
	const bigtime_t rests[] = { 3000000, 8000000, 15000000 };
	for (bigtime_t rest : rests) {
		if (CycleTray(device.String(), rest) != B_OK)
			return false;
		for (int tries = 0; tries < 6; tries++) {
			MountAudioCD();
			if (IsMountedDisc(device))
				return true;
			snooze(2000000);
		}
	}
	return false;
}


struct DriveReportRequest {
	BMessenger						target;
	BString							title;
	std::vector<DriveReportEntry>	entries;
};


static int32
DriveReportThread(void* data)
{
	DriveReportRequest* request = static_cast<DriveReportRequest*>(data);
	BMessage done(kMsgShowDriveReport);
	done.AddString("title", request->title);
	done.AddString("report", BuildDrivesReport(request->entries));
	request->target.SendMessage(&done);
	delete request;
	return 0;
}


struct TrayRequest {
	BString		device;
	BString		name;
	BMessenger	target;
	bool		close;
	bool		mount;		// the disc is in but Haiku hasn't mounted it
	bool		canClose;
};


static int32
TrayThread(void* data)
{
	TrayRequest* request = static_cast<TrayRequest*>(data);
	if (request->mount) {
		bool mounted = false;
		for (int tries = 0; tries < 5 && !mounted; tries++) {
			MountAudioCD();
			mounted = IsMountedDisc(request->device);
			if (!mounted)
				snooze(2000000);
		}
		if (!mounted)
			HealUnmountedDisc(request->device, request->canClose);
	} else if (request->close) {
		status_t status = LoadTray(request->device.String());
		if (status == B_NOT_SUPPORTED) {
			BMessage refused(kMsgTrayRefused);
			refused.AddString("name", request->name);
			request->target.SendMessage(&refused);
		} else if (status == B_OK) {
			for (int tries = 0; tries < 20 && !DriveHasMedia(request->device.String()); tries++)
				snooze(2000000);
			MountAudioCD();
		}
	} else
		OpenTray(request->device.String());
	request->target.SendMessage(kMsgSyncPanels);
	delete request;
	return 0;
}


// What an empty tab says, by what its drive is holding.
const char*
DiscPanel::_EmptyText() const
{
	if (fTray == TRAY_HAS_DISC) {
		if (fCanClose)
			return B_TRANSLATE("Haiku hasn't noticed the disc in this drive. CD Masher is "
				"asking it to look, and will move the tray if that doesn't help. Or click Mount.");
		return B_TRANSLATE("Haiku hasn't noticed the disc in this drive. Click Mount, or open the "
			"tray and close it again by hand.");
	}
	if (fTray == TRAY_OPENED)
		return B_TRANSLATE("The tray is open.");
	return B_TRANSLATE("Insert an audio CD.");
}


void
DiscPanel::SetDriveState(const BString& name, TrayCondition tray, bool canClose)
{
	bool changed = name != fDriveModel || tray != fTray || canClose != fCanClose;
	fDriveModel = name;
	fTray = tray;
	fCanClose = canClose;
	if (changed) {
		fEject->SetValue(fSettings.EjectFor(fDriveModel));
		_UpdateControls();
		if (fAlbum.tracks.empty() && fRipThread < 0 && fEjectedOutcome.IsEmpty()) {
			fStatus->SetFont(be_plain_font);
			fStatus->SetText(_EmptyText());
		}
		// the drive says nothing is in it, and this tab still shows a disc: look again
		if ((tray == TRAY_EMPTY || tray == TRAY_OPENED) && !fDisc.id.IsEmpty() && fRipThread < 0)
			PostMessage(kMsgScan);
	}
}


void
DiscPanel::ToggleAutoRip()
{
	fAutoRip->SetValue(fAutoRip->Value() == B_CONTROL_ON ? B_CONTROL_OFF : B_CONTROL_ON);
	_SaveSettings();
}


void
DiscPanel::ToggleEject()
{
	fEject->SetValue(fEject->Value() == B_CONTROL_ON ? B_CONTROL_OFF : B_CONTROL_ON);
	_SaveSettings();
}


bool
DiscPanel::AutoRipOn() const
{
	return fAutoRip->Value() == B_CONTROL_ON;
}


bool
DiscPanel::EjectOn() const
{
	return fEject->Value() == B_CONTROL_ON;
}


// Eject, or with nothing in the drive, open or close its tray.
void
DiscPanel::_Eject()
{
	if (fRipThread >= 0)
		return;
	if (fDisc.id.IsEmpty()) {
		if (fDriveChoice.IsEmpty())
			return;
		bool close = fTray == TRAY_OPENED && fCanClose;
		bool mount = fTray == TRAY_HAS_DISC;
		fStatus->SetFont(be_plain_font);
		fStatus->SetText(mount ? B_TRANSLATE("Mounting the disc" B_UTF8_ELLIPSIS)
			: close ? B_TRANSLATE("Closing the tray" B_UTF8_ELLIPSIS)
			: B_TRANSLATE("Opening the tray" B_UTF8_ELLIPSIS));
		StartThread(TrayThread, "tray", new TrayRequest{ fDriveChoice, fDriveModel,
			BMessenger(this), close, mount, fCanClose });
		return;
	}
	_PauseAutoRip();
	fEjectedOutcome = "";
	fStatus->SetFont(be_plain_font);
	fStatus->SetText(B_TRANSLATE("Ejecting" B_UTF8_ELLIPSIS));
	EjectRequest* request = new EjectRequest{ fDisc, BMessenger(this) };
	StartThread(EjectThread, "eject disc", request);
}


// With a drive chosen, discs coming and going in the others change nothing.
bool
DiscPanel::_AffectsChosenDrive(BMessage* message, int32 opcode)
{
	if (fDriveChoice.IsEmpty())
		return true;
	dev_t volume = message->GetInt32(opcode == B_DEVICE_MOUNTED ? "new device" : "device", -1);
	// a volume that has been unmounted can't be asked about its drive, so it is this panel's
	// only if it is the volume of the disc shown here: ejecting another drive changes nothing
	// (when the volume of this panel's disc isn't known, any unmount is looked at, to be safe)
	if (opcode != B_DEVICE_MOUNTED)
		return fDiscDevice < 0 || volume == fDiscDevice;
	fs_info info;
	return volume < 0 || fs_stat_dev(volume, &info) != B_OK
		|| fDriveChoice == info.device_name;
}


void
DiscPanel::_Scan()
{

	if (fEjectedOutcome.IsEmpty())
		fStatus->SetText(B_TRANSLATE("Reading the disc" B_UTF8_ELLIPSIS));
	fEdited = false;
	BString email;
	if (fSettings.useGnudb && ValidEmail(fSettings.gnudbEmail))
		email = fSettings.gnudbEmail;
	static bool sMounted = false;
	bool mount = !sMounted;
	sMounted = true;
	ScanRequest* request = new ScanRequest{ BMessenger(this), ++fScanGeneration, fDriveChoice, email,
		fSettings.useMusicBrainz, fSettings.useCDText,
		fSettings.useDiscogsInfo && DiscogsReady(), mount, fSettings.ChosenReleases() };
	StartThread(ScanThread, "disc scan", request);
	_UpdateControls();
}


void
DiscPanel::StartQueuedRip()
{
	if (fQueuedRip && fRipThread < 0 && !fAlbum.tracks.empty())
		_StartRip();
}


void
DiscPanel::_ClearDisc(const char* status)
{
	fQueuedRip = false;
	_HideRecordBanner();
	fDisc = Disc();
	fDiscDevice = -1;
	// the disc that was sent away has left this drive: if it comes back, it is a new insertion
	if (fShared.sentFrom == fDriveChoice) {
		fShared.sentAway = "";
		fShared.sentFrom = "";
	}
	fLibraryKey = "";
	fLibraryVerified = false;
	// what the library held was for the disc that has gone; the next one is looked at afresh
	fRipSession = false;
	fOutcomeCurrent = false;
	fLibraryChecked = false;
	fLibraryHave.clear();
	fLibraryGood.clear();
	fLibraryMissingFormats = 0;
	fLibraryMissingNames = "";
	fLibrarySummary = "";
	fLibraryFolder = "";
	fDriveName = "";
	TraySetDisc(this, false, "", "");
	bool ejected = !fEjectedOutcome.IsEmpty();
	fCDTextAsked = false;
	if (!ejected) {
		fRipDone = false;
		fStatus->SetFont(be_plain_font);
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
DiscPanel::_BestSource() const
{
	int32 preferred = fSettings.preferredSource;
	// a match that is only a guess is shown only when there is nothing better
	for (int pass = 0; pass < 2; pass++) {
		auto usable = [&](int32 source) {
			return !fSources[source].empty() && _SourceOn(source)
				&& (pass == 1 || !fSources[source].front().guess);
		};
		if (preferred >= 0 && preferred < SOURCE_COUNT && usable(preferred))
			return preferred;
		for (int32 source = 0; source < SOURCE_COUNT; source++) {
			if (usable(source))
				return source;
		}
	}
	return SOURCE_DISC;
}


void
DiscPanel::_ShowSource(int32 source)
{
	fSource = source;
	fMatches = fSources[source];
	_ShowMatch(0);
	_UpdateSources();
}


struct CDTextRequest {
	BMessenger	target;
	int32		generation;
	Disc		disc;
};


static int32
CDTextThread(void* data)
{
	CDTextRequest* request = static_cast<CDTextRequest*>(data);
	std::vector<Album>* own = new std::vector<Album>;
	status_t status = ReadCDText(request->disc, *own);
	ScanRequest answer;
	answer.target = request->target;
	answer.generation = request->generation;
	SendMatches(answer, kMsgOtherMatches, SOURCE_CDTEXT, status, own);
	delete request;
	return 0;
}


// The disc's own text is read when it is chosen: some drives spend ten seconds over it.
void
DiscPanel::_ReadCDText()
{
	fCDTextAsked = true;
	fStatus->SetFont(be_plain_font);
	fStatus->SetText(B_TRANSLATE("Reading the disc's CD-Text" B_UTF8_ELLIPSIS));
	StartThread(CDTextThread, "read cd-text",
		new CDTextRequest{ BMessenger(this), fScanGeneration, fDisc });
}


// whether the preferences have this source turned on
bool
DiscPanel::_SourceOn(int32 source) const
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
DiscPanel::_UpdateSources()
{
	BMenu* menu = fSourceMenu->Menu();
	menu->RemoveItems(0, menu->CountItems(), true);
	// the person's own edits from an earlier rip are listed first, when there are some
	if (!fSources[SOURCE_SAVED].empty()) {
		BString label(SourceName(SOURCE_SAVED));
		BMessage* message = new BMessage(kMsgSource);
		message->AddInt32("source", SOURCE_SAVED);
		BMenuItem* item = new BMenuItem(label, message);
		item->SetTarget(this);
		item->SetMarked(fSource == SOURCE_SAVED);
		menu->AddItem(item);
		if (fSource == SOURCE_SAVED)
			fSourceMenu->MenuBar()->ItemAt(0)->SetLabel(label);
	}
	for (int32 position = 0; position < SOURCE_COUNT; position++) {
		const int32 source = kSourceOrder[position];
		if (!_SourceOn(source) && source != fSource)
			continue;
		BString label(SourceName(source));
		int32 count = fSources[source].size();
		if (source == SOURCE_CDTEXT && !fCDTextAsked && count == 0)
			label << " " << B_TRANSLATE("(read when chosen)");
		else if (source != SOURCE_DISC) {
			label << " (" << count;
			if (fNewBySource[source] > 0)
				label << ", " << fNewBySource[source] << " " << B_TRANSLATE("new");
			label << ")";
		}
		BMessage* message = new BMessage(kMsgSource);
		message->AddInt32("source", source);
		BMenuItem* item = new BMenuItem(label, message);
		item->SetTarget(this);
		// CD-Text is read when chosen, so it can be chosen before there is anything to show
		item->SetEnabled(count > 0 || (source == SOURCE_CDTEXT && !fCDTextAsked));
		item->SetMarked(source == fSource);
		menu->AddItem(item);
		if (source == fSource)
			fSourceMenu->MenuBar()->ItemAt(0)->SetLabel(label);
	}
	// for a disc nothing matched, or matched only on its length
	menu->AddSeparatorItem();
	BMenuItem* search = new BMenuItem(B_TRANSLATE("Search by name" B_UTF8_ELLIPSIS),
		new BMessage(kMsgSearchByName));
	search->SetTarget(this);
	search->SetEnabled(fRipThread < 0 && !fAlbum.tracks.empty());
	menu->AddItem(search);
}


void
DiscPanel::_SourceArrived(BMessage* message)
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
					? B_TRANSLATE("gnudb turned the request down: it doesn't know this "
						"version of CD Masher yet.")
					: B_TRANSLATE("Couldn't reach gnudb."));
		}
		if (source == SOURCE_CDTEXT) {
			fStatus->SetText(status == B_ENTRY_NOT_FOUND
				? B_TRANSLATE("This disc has no CD-Text.")
				: B_TRANSLATE("The drive couldn't read CD-Text."));
			_UpdateSources();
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
			// a release matched on the disc's length alone is probably another album's
			if (album.hasCover && !album.guess) {
				BString label("MusicBrainz: ");
				label << album.title;
				if (!album.MatchDescription().IsEmpty())
					label << " (" << album.MatchDescription() << ")";
				fCaaCovers.push_back({ album.releaseID, label, 0 });
			}
		}
		fStatus->SetText(B_TRANSLATE("Ready."));
		_CheckLibrary();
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

	// a match picked on an earlier rip stays first, even if it isn't among these (it may have
	// been found by name or ID)
	if (fSaved.valid && !fSaved.edited && fSaved.source == source) {
		std::vector<Album>& list = fSources[source];
		bool found = false;
		if (!fSaved.album.releaseID.IsEmpty()) {
			for (size_t i = 0; i < list.size() && !found; i++) {
				if (list[i].releaseID == fSaved.album.releaseID) {
					std::rotate(list.begin(), list.begin() + i, list.begin() + i + 1);
					found = true;
				}
			}
			if (!found)
				list.insert(list.begin(), fSaved.album);
		}
		if (source == fSource && !fEdited && fRipThread < 0)
			fMatches = list;
	}
	_FindNewMatches(source);

	// CD-Text was asked for by choosing it, so show it
	if (source == SOURCE_CDTEXT && fCDTextAsked && !matches.empty() && !fEdited) {
		fSourcePicked = true;
		fCoverPinned = false;
		_ShowSource(SOURCE_CDTEXT);
		return;
	}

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
DiscPanel::_StartCountdownIfSettled()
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
DiscPanel::_ShowMatch(int32 index)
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
	} else {
		fByDefault = true;
		fAnchor = -1;
	}
	fEdited = false;
	fArtistAnchor = "";

	fArtist->SetText(fAlbum.artist);
	fTitle->SetText(fAlbum.title);
	TraySetDisc(this, !fDisc.id.IsEmpty(), fAlbum.artist, fAlbum.title);
	fYear->SetText(fAlbum.year);
	fReleased->SetText(fAlbum.releaseDate);
	fGenre->SetText(fAlbum.genre);
	if (fAlbum.sourcedGenre.IsEmpty() || fAlbum.sourcedGenre == fAlbum.genre)
		fGenre->SetToolTip((const char*)NULL);
	else {
		BString hint(B_TRANSLATE("The source said: %genre%"));
		hint.ReplaceFirst("%genre%", fAlbum.sourcedGenre);
		fGenre->SetToolTip(hint.String());
	}
	fDiscNumber->SetText(BString() << fAlbum.disc);
	fDiscCount->SetText(BString() << fAlbum.discCount);
	fCompilation->SetValue(fAlbum.compilation);

	_UpdateMatchLabel();

	_FillTracks();
	_LoadCredits();
	_RebuildCovers();
	_ChooseDefaultCover();
	_FindMoreCovers();
	_UpdatePreview();
	_UpdateControls();
	// what the library already holds of this disc, whichever source the details came from
	_CheckLibrary();
}


void
DiscPanel::_UpdateMatchLabel()
{
	BString text;
	text.SetToFormat(B_TRANSLATE("Match %d of %d"), (int)fMatch + 1, (int)fMatches.size());
	BString release;
	if (fSource == SOURCE_SAVED)
		release = B_TRANSLATE("kept from the last rip of this disc");
	else if (fSource == SOURCE_CDTEXT)
		release = B_TRANSLATE("Text stored on the disc");
	else if (fSource == SOURCE_DISC)
		release = B_TRANSLATE("What Haiku shows for the disc");
	else
		release = fAlbum.MatchDescription();
	if (!release.IsEmpty())
		text << ": " << release;
	// a match that wasn't on offer when the details were saved is worth a look
	if (fNewMatches > 0) {
		BString fresh;
		fresh.SetToFormat(fNewMatches == 1 ? B_TRANSLATE("%d new match since you saved this")
			: B_TRANSLATE("%d new matches since you saved this"), (int)fNewMatches);
		text << "  \xC2\xB7  " << fresh;
	}
	fMatchLabel->SetHighUIColor(fNewMatches > 0 ? B_LINK_TEXT_COLOR : B_PANEL_TEXT_COLOR);
	fMatchLabel->SetText(text);
	fMatchLabel->SetToolTip(text.String());
}


// A match the lookup offers now that wasn't on offer when this disc was last ripped.
void
DiscPanel::_FindNewMatches(int32 source)
{
	if (!fSaved.valid || source < 0 || source >= SOURCE_COUNT)
		return;
	BString asked;
	asked << "src:" << source;
	if (std::find(fSaved.offered.begin(), fSaved.offered.end(), asked) == fSaved.offered.end()) {
		_UpdateMatchLabel();
		return;
	}
	int32 fresh = 0;
	for (const Album& album : fSources[source]) {
		if (album.releaseID.IsEmpty() || album.guess)
			continue;
		BString key;
		key << source << ":" << album.releaseID;
		if (std::find(fSaved.offered.begin(), fSaved.offered.end(), key) == fSaved.offered.end())
			fresh++;
	}
	fNewBySource[source] = fresh;
	fNewMatches = 0;
	for (int32 count : fNewBySource)
		fNewMatches += count;
	_UpdateMatchLabel();
}


// The details the person decided on when they last ripped this disc go back on screen at once,
// without waiting for the lookups, which carry on in the background.
void
DiscPanel::_ApplySaved()
{
	SavedDisc saved;
	if (!LoadSavedDisc(fDisc.id, saved) || saved.album.tracks.size() != fDisc.info.tracks.size())
		return;
	// where the tracks are comes from the disc in the drive now
	for (size_t i = 0; i < saved.album.tracks.size(); i++) {
		Track& track = saved.album.tracks[i];
		const Track& onDisc = fDisc.info.tracks[i];
		if (track.length <= 0)
			track.length = onDisc.length;
		track.number = onDisc.number;
		track.frames = onDisc.frames;
		track.startFrame = onDisc.startFrame;
		track.path = onDisc.path;
	}
	fSaved = saved;
	const int32 source = saved.edited ? SOURCE_SAVED
		: (saved.source >= 0 && saved.source < SOURCE_COUNT ? saved.source : SOURCE_DISC);
	std::vector<Album>& list = fSources[source];
	if (!list.empty() && (source == SOURCE_DISC
			|| (!saved.album.releaseID.IsEmpty()
				&& list.front().releaseID == saved.album.releaseID)))
		list.erase(list.begin());
	list.insert(list.begin(), saved.album);
	fSourcePicked = true;
	fCoverPinned = false;
	fSavedCover = saved.cover;
	_ShowSource(source);
	fStatus->SetText(B_TRANSLATE("Using the details you saved for this disc."));
}


// On Rip, and only then, the person has said these are the details they want: remember them.
// A rip that took the first match untouched decides nothing, so a better match can apply later.
void
DiscPanel::_SaveDecisions()
{
	if (fDisc.id.IsEmpty() || fAlbum.tracks.empty() || fSource < 0)
		return;
	const bool ownEdits = fEdited || fSource == SOURCE_SAVED;
	if (!ownEdits && !fSourcePicked)
		return;
	SavedDisc saved;
	saved.valid = true;
	saved.edited = ownEdits;
	saved.source = fSource == SOURCE_SAVED ? fSaved.source : fSource;
	saved.album = fAlbum;
	saved.cover = fCoverID;
	for (int32 source : { (int32)SOURCE_MUSICBRAINZ, (int32)SOURCE_DISCOGS }) {
		if (!_SourceOn(source))
			continue;
		saved.offered.push_back(BString("src:") << source);
		for (const Album& album : fSources[source]) {
			if (!album.releaseID.IsEmpty() && !album.guess)
				saved.offered.push_back(BString() << source << ":" << album.releaseID);
		}
	}
	StoreSavedDisc(fDisc.id, saved);
	fSaved = saved;
	fNewMatches = 0;
	for (int32& fresh : fNewBySource)
		fresh = 0;
	_UpdateMatchLabel();
}


void
DiscPanel::_SwitchMatch(int32 step)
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
	fSourcePicked = true;
	// saved first, so the label can say it's remembered
	if (!fMatches[next].releaseID.IsEmpty()) {
		fSettings.SetChosenRelease(fDisc.id, fMatches[next].releaseID);
		_SaveSettings();
	}
	_ShowMatch(next);
}


// When the album artist is changed, the old name is replaced by the new one inside each track's
// artist, so "Name feat. Someone" becomes "New Name feat. Someone" and nothing else changes.
void
DiscPanel::_ApplyArtistChange()
{
	delete fArtistTimer;
	fArtistTimer = NULL;
	BString from(fArtistAnchor);
	fArtistAnchor = "";
	const BString& to = fAlbum.artist;
	if (from.IsEmpty() || to.IsEmpty() || from == to || fRipThread >= 0 || fMatch < 0)
		return;
	int32 changed = 0;
	for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
		BString artist(fAlbum.tracks[i].artist);
		// one that already says the new name (it may contain the old one) stays as it is
		if (artist.FindFirst(from) < 0 || artist.FindFirst(to) >= 0)
			continue;
		artist.ReplaceAll(from, to);
		fAlbum.tracks[i].artist = artist;
		if (i < fMatches[fMatch].tracks.size())
			fMatches[fMatch].tracks[i].artist = artist;
		changed++;
		if (i < fRows.size())
			_UpdateRow(i);
	}
	if (changed > 0) {
		BString text;
		text.SetToFormat(B_TRANSLATE("The artist changed on %d tracks too."), (int)changed);
		fStatus->SetFont(be_plain_font);
		fStatus->SetText(text);
		_ShowTrack();
		_UpdatePreview();
	}
}


bool
DiscPanel::_ReadFields()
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
	{
		BString before(fAlbum.artist);
		text(fAlbum.artist, fArtist);
		if (fAlbum.artist != before) {
			// the first name of this run of edits is what the tracks' artists are changed from
			if (fArtistAnchor.IsEmpty())
				fArtistAnchor = before;
			BMessage settled(kMsgArtistSettled);
			delete fArtistTimer;
			fArtistTimer = new BMessageRunner(BMessenger(this), &settled, 1500000, 1);
		}
	}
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
DiscPanel::_FillTracks()
{
	int32 current = _SelectedTrack();
	ClearRows(fTracks);
	fRows.clear();
	if (fAlbum.tracks.empty())
		fByDefault = true;
	if (fCheckColumn != NULL)
		fCheckColumn->SetByDefault(fByDefault);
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


// Prepares the other release's audio like kept audio, and encodes it as this track.
void
DiscPanel::_StartSubstitute()
{
	if (fSubIndex < 0 || fSubIndex >= (int32)fAlbum.tracks.size() || fRipThread >= 0)
		return;
	std::vector<Format> formats;
	for (int32 row = 0; row < kRows; row++) {
		if (fEnabled[row]->Value() == B_CONTROL_ON)
			formats.push_back(_RowFormat(row));
	}
	if (formats.empty()) {
		(new BAlert("substitute", B_TRANSLATE("Choose a format to save in first."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	fStatus->SetFont(be_plain_font);
	fStatus->SetText(B_TRANSLATE("Preparing the other release's audio" B_UTF8_ELLIPSIS));
	BString wav(RetryWorkFolder());
	wav << "/substitute-" << fAlbum.tracks[fSubIndex].number << ".wav";
	RetryEntry base;
	base.index = fSubIndex;
	base.method = BString("substituted from ") << fSubDescription;
	if (!PrepareSubstitute(fSubPath, wav, base, fCancel)) {
		fStatus->SetText("");
		(new BAlert("substitute", B_TRANSLATE("That file couldn't be read."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	fRetry.clear();
	for (Format format : formats) {
		RetryEntry entry = base;
		entry.format = format;
		fRetry.push_back(entry);
	}
	// the track is as long as the audio that stands in for it
	fAlbum.tracks[fSubIndex].length = base.length * 1000000LL / (44100 * 4);
	fRetrying = true;
	_StartRip();
	if (fRipThread < 0)
		fRetrying = false;
}


// The tabs, other than this one, whose drive is empty and hasn't read the banner's tracks.
std::vector<DiscPanel*>
DiscPanel::_FreeDrives() const
{
	std::vector<DiscPanel*> free;
	if (fShared.panels == NULL)
		return free;
	for (DiscPanel* panel : *fShared.panels) {
		// any drive that isn't ripping, even one holding a disc: it is offered again once idle
		if (panel == this || panel->Drive().IsEmpty() || panel->Ripping())
			continue;
		BString model(panel->DriveModel());
		const int32 comma = model.FindFirst(", firmware");
		if (comma >= 0)
			model.Truncate(comma);
		if (std::find(fBannerTried.begin(), fBannerTried.end(), model) == fBannerTried.end())
			free.push_back(panel);
	}
	return free;
}


// The drives a disc can go to, to pick one; they are the ones that haven't tried it.
void
DiscPanel::_ShowDriveMenu(uint32 what, bool orJustStop)
{
	BPopUpMenu* menu = new BPopUpMenu("drives", false, false);
	for (DiscPanel* panel : _FreeDrives()) {
		BMessage* pick = new BMessage(what == 0 ? (uint32)kMsgSendDisc : what);
		pick->AddPointer("panel", panel);
		BString label(panel->DriveModel());
		const int32 comma = label.FindFirst(", firmware");
		if (comma >= 0)
			label.Truncate(comma);
		if (panel->HasDisc())
			label << " (" << panel->DiscTitle() << ")";
		menu->AddItem(new BMenuItem(label, pick));
	}
	if (menu->CountItems() == 0) {
		BMenuItem* none = new BMenuItem(B_TRANSLATE("No other drive is idle right now"), NULL);
		none->SetEnabled(false);
		menu->AddItem(none);
	}
	if (orJustStop) {
		menu->AddSeparatorItem();
		menu->AddItem(new BMenuItem(B_TRANSLATE("Just stop and eject"),
			new BMessage(kMsgStruggleStop)));
	}
	menu->SetTargetForItems(this);
	BPoint where;
	uint32 buttons;
	GetMouse(&where, &buttons, false);
	ConvertToScreen(&where);
	menu->Go(where, true, true, true);
}


// The disc is going to another drive, to be tried there.
void
DiscPanel::SendDiscAway()
{
	fShared.sentAway = fDisc.id;
	fShared.sentFrom = fDriveChoice;
	_HideRecordBanner();
	_Eject();
}


// The tracks of this disc the library lacks, or has but couldn't verify.
int32
DiscPanel::_LibraryGaps() const
{
	int32 gaps = 0;
	for (const Track& track : fAlbum.tracks) {
		if (track.number >= fDisc.firstTrack && fLibraryGood.count(track.number) == 0)
			gaps++;
	}
	return gaps;
}


void
DiscPanel::_RipLibraryGaps()
{
	if (fRipThread >= 0)
		return;
	std::vector<bool> chosen(fAlbum.tracks.size(), false);
	bool any = false;
	for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
		if (fAlbum.tracks[i].number >= fDisc.firstTrack
				&& fLibraryGood.count(fAlbum.tracks[i].number) == 0) {
			chosen[i] = true;
			any = true;
		}
	}
	if (!any)
		return;
	_ChooseTracks(chosen, false);
	_HideNotice();
	fLibraryDecided = true;
	PostMessage(kMsgRip);
}


// Whether the library already holds this disc, so a double isn't ripped without knowing it.
void
DiscPanel::_CheckLibrary()
{
	if (fDisc.id.IsEmpty() || fRipThread >= 0 || (fRipSession && fLastRipDisc == fDisc.id))
		return;
	const BString key = BString(fDisc.id) << "|" << fAlbum.releaseID;
	if (key == fLibraryKey)
		return;
	fLibraryKey = key;
	fLibraryVerified = false;
	LibraryRequest* request = new LibraryRequest{ BMessenger(this), fScanGeneration, key,
		fDisc.id, std::vector<BString>() };
	// the folder the names would put each track in, in every format that has one
	if (!fAlbum.tracks.empty()) {
		for (int32 format = 0; format < FORMAT_IMAGE; format++) {
			if (fSettings.formats[format].folder.IsEmpty())
				continue;
			Output output;
			output.format = (Format)format;
			output.folder = fSettings.formats[format].folder;
			output.names = fSettings.names;
			BPath parent;
			if (BPath(OutputPath(fAlbum, fAlbum.tracks[0], output).String()).GetParent(&parent)
					== B_OK)
				request->folders.push_back(BString(parent.Path()));
		}
	}
	StartThread(LibraryThread, "library check", request);
}


// What the track's status says of it: a database vouches for it.
bool
DiscPanel::_TrackVerified(int32 index) const
{
	if (index < 0 || index >= (int32)fStatuses.size())
		return false;
	const BString& status = fStatuses[index];
	return status == B_TRANSLATE("AccurateRip ✔") || status == B_TRANSLATE("CTDB ✔")
		|| status == B_TRANSLATE("Repaired ✔") || status.StartsWith(B_TRANSLATE("Drives agree"));
}


// Whether this drive has read this disc before: its name is in the notes of a track.
bool
DiscPanel::_DriveHasRead()
{
	BString here(fDriveModel);
	const int32 comma = here.FindFirst(", firmware");
	if (comma >= 0)
		here.Truncate(comma);
	if (here.IsEmpty() || fDisc.id.IsEmpty())
		return false;
	for (const Track& track : fAlbum.tracks) {
		TrackRecord record;
		if (!LoadRecord(fDisc.id, track.number, record))
			continue;
		if (std::find(record.drives.begin(), record.drives.end(), here) != record.drives.end())
			return true;
	}
	return false;
}


// The facts about this disc, and the one strip they call for.
bool
DiscPanel::_UpdateAdvice(bool afterRip)
{
	if (fDisc.id.IsEmpty() || fRipThread >= 0)
		return false;
	// a disc just sent to another drive is being tried again: the strip has nothing to add
	if (!afterRip && fDisc.id == fShared.sentAway && fDriveChoice == fShared.sentFrom) {
		_HideRecordBanner();
		return false;
	}
	fBannerRecords.clear();
	for (const Track& track : fAlbum.tracks) {
		TrackRecord record;
		if (LoadRecord(fDisc.id, track.number, record))
			fBannerRecords.push_back(record);
	}
	fBannerTried.clear();
	for (const TrackRecord& record : fBannerRecords) {
		for (const BString& drive : record.drives) {
			if (std::find(fBannerTried.begin(), fBannerTried.end(), drive) == fBannerTried.end())
				fBannerTried.push_back(drive);
		}
	}
	auto modelOf = [](const BString& name) {
		BString model(name);
		const int32 comma = model.FindFirst(", firmware");
		if (comma >= 0)
			model.Truncate(comma);
		return model;
	};
	auto tried = [&](const BString& model) {
		return std::find(fBannerTried.begin(), fBannerTried.end(), model) != fBannerTried.end();
	};

	AdviceFacts facts = afterRip ? fRipFacts : AdviceFacts();
	facts.afterRip = afterRip;
	for (const Track& track : fAlbum.tracks)
		facts.totalTracks += track.number >= fDisc.firstTrack ? 1 : 0;
	facts.libraryChecked = fLibraryChecked;
	facts.inLibrary = (int)fLibraryHave.size();
	facts.libraryGood = (int)fLibraryGood.size();
	facts.missingFormats = (int)fLibraryMissingFormats;
	facts.hasFolder = !fLibraryFolder.IsEmpty();
	facts.noted = (int)fBannerRecords.size();
	facts.drivesTried = (int)fBannerTried.size();
	facts.thisDriveTried = tried(modelOf(fDriveModel));
	// a drive that wasn't identified has no history to look up
	if (modelOf(fDriveModel).IsEmpty())
		facts.thisDriveCareful = true;
	else if (facts.thisDriveTried && !fBannerRecords.empty()) {
		// only what happened since these notes began counts: forgetting starts over
		time_t since = fBannerRecords[0].created;
		for (const TrackRecord& record : fBannerRecords)
			since = std::min(since, record.created);
		DriveHistory(fDisc.id, modelOf(fDriveModel), since, facts.thisDriveCareful,
			facts.thisDriveRecovered);
	}
	// the drives that haven't had a go, whether or not they are free just now
	facts.freeDrives = 0;
	facts.everyDriveTried = true;
	if (fShared.panels != NULL) {
		for (DiscPanel* panel : *fShared.panels) {
			if (panel == this || panel->Drive().IsEmpty() || tried(modelOf(panel->DriveModel())))
				continue;
			facts.freeDrives++;
			facts.everyDriveTried = false;
		}
	}
	if (!facts.thisDriveTried)
		facts.everyDriveTried = false;

	const Advice advice = ChooseAdvice(facts);
	fAdviceAfterRip = afterRip;
	if (advice.kind == ADVICE_NONE) {
		_HideNotice();
		return false;
	}
	return _ShowAdvice(advice, facts);
}


// Says it: the two lines and the buttons.
bool
DiscPanel::_ShowAdvice(const Advice& advice, const AdviceFacts& facts)
{
	const int32 unverified = facts.afterRip ? std::max(0, facts.ripped - facts.verified)
		: facts.noted;
	BString suspects;
	for (size_t i = 0; i < fBannerRecords.size() && i < 2; i++)
		suspects << (suspects.IsEmpty() ? "" : ", ") << fBannerRecords[i].title;
	if (fBannerRecords.size() > 2) {
		BString more;
		more.SetToFormat(B_TRANSLATE(", and %d more"), (int)fBannerRecords.size() - 2);
		suspects << more;
	}
	BString all;
	for (const TrackRecord& record : fBannerRecords)
		all << record.trackNumber << ". " << record.title << "\n";
	BString head, sub, tip(all);
	auto plural = [&](int32 n, const char* one, const char* many) {
		BString text;
		text.SetToFormat(n == 1 ? one : many, (int)n);
		return text;
	};
	switch (advice.kind) {
		case ADVICE_LIBRARY_COMPLETE:
			head = B_TRANSLATE("Already in your library, and verified.");
			sub = fLibrarySummary;
			break;
		case ADVICE_LIBRARY_FORMAT_MISSING:
			head.SetToFormat(B_TRANSLATE("In your library and verified, but not yet as %s."),
				fLibraryMissingNames.String());
			sub = fLibrarySummary;
			break;
		case ADVICE_LIBRARY_TRACKS_MISSING:
			head.SetToFormat(B_TRANSLATE("Already in your library: %d of %d tracks."),
				(int)facts.inLibrary, (int)facts.totalTracks);
			sub = fLibrarySummary;
			break;
		case ADVICE_LIBRARY_UNVERIFIED:
			head = plural(facts.totalTracks - facts.libraryGood,
				B_TRANSLATE("%d track in your library isn't verified."),
				B_TRANSLATE("%d tracks in your library aren't verified."));
			sub = fLibrarySummary;
			break;
		case ADVICE_NOTES_FILES_GONE:
			head = plural(unverified, B_TRANSLATE("An earlier try left notes for %d track, but "
				"its file isn't in the library."), B_TRANSLATE("An earlier try left notes for %d "
				"tracks, but their files aren't in the library."));
			sub = BString(B_TRANSLATE("Suspect: ")) << suspects;
			break;
		case ADVICE_NOTES_NEW_DRIVE:
			head = plural(unverified, B_TRANSLATE("%d track didn't verify last time. Try it in "
				"this drive?"), B_TRANSLATE("%d tracks didn't verify last time. Try them in "
				"this drive?"));
			sub = BString(B_TRANSLATE("Suspect: ")) << suspects;
			if (!fLibrarySummary.IsEmpty())
				sub << "  \xC2\xB7  " << B_TRANSLATE("In your library: ") << fLibrarySummary;
			break;
		case ADVICE_NOTES_THIS_TRIED:
			head = facts.thisDriveCareful
				? plural(unverified, B_TRANSLATE("This drive has done what it can with this "
					"disc: %d track still didn't verify."), B_TRANSLATE("This drive has done "
					"what it can with this disc: %d tracks still didn't verify."))
				: plural(unverified, B_TRANSLATE("%d track still didn't verify."),
					B_TRANSLATE("%d tracks still didn't verify."));
			if (facts.freeDrives > 0) {
				sub = plural(facts.drivesTried, B_TRANSLATE("%d drive has tried"),
					B_TRANSLATE("%d drives have tried"));
				sub << "; " << plural(facts.freeDrives, B_TRANSLATE("%d hasn't yet. Suspect: "),
					B_TRANSLATE("%d haven't yet. Suspect: "));
			} else if (!facts.thisDriveCareful) {
				sub = B_TRANSLATE("This drive has only read it plainly. Suspect: ");
			} else {
				sub = B_TRANSLATE("No other drive is left; Recover rereads the doubtful spots. "
					"Suspect: ");
			}
			sub << suspects;
			break;
		case ADVICE_BEST_WE_COULD_DO:
			head = B_TRANSLATE("This is the best we could do.");
			sub = plural(unverified, B_TRANSLATE("%d track matches neither database after "),
				B_TRANSLATE("%d tracks match neither database after "));
			sub << plural(std::max<int32>(1, facts.drivesTried), B_TRANSLATE("%d drive."),
				B_TRANSLATE("%d drives."));
			{
				BString heard;
				for (const TrackRecord& record : fBannerRecords) {
					if (!record.audibility.IsEmpty())
						heard << (heard.IsEmpty() ? "" : "  ") << record.title << ": "
							<< record.audibility;
				}
				if (!heard.IsEmpty())
					sub << " " << heard;
				else
					sub << " " << B_TRANSLATE("Most likely they sound fine.");
			}
			if (!suspects.IsEmpty())
				sub << "  \xC2\xB7  " << suspects;
			break;
		case ADVICE_ENCODE_FAILED:
			head = plural(facts.failedEncodes, B_TRANSLATE("%d file didn't save."),
				B_TRANSLATE("%d files didn't save."));
			sub = B_TRANSLATE("The audio was kept, so the disc isn't read again.");
			break;
		case ADVICE_UNCERTAIN:
			head = plural(facts.uncertain, B_TRANSLATE("%d track couldn't be confirmed: the two "
				"reads disagreed."), B_TRANSLATE("%d tracks couldn't be confirmed: the two reads "
				"disagreed."));
			sub = (facts.nothingMatched || !facts.databasesKnowDisc)
				? B_TRANSLATE("No database could confirm it either. The best copy is saved; "
					"listen to it before you keep it.")
				: B_TRANSLATE("The best copy is saved; listen to it before you keep it.");
			break;
		case ADVICE_UNVERIFIED_REST_OK:
			head = plural(unverified, facts.restOfDiscVerified
				? B_TRANSLATE("%d track didn't verify, though the rest of the disc did.")
				: B_TRANSLATE("%d track didn't verify."), facts.restOfDiscVerified
				? B_TRANSLATE("%d tracks didn't verify, though the rest of the disc did.")
				: B_TRANSLATE("%d tracks didn't verify."));
			sub = facts.carefulDone
				? B_TRANSLATE("This drive has done what it can; another drive may read it "
					"differently.")
				: facts.restOfDiscVerified
				? B_TRANSLATE("Probably a misread: another read may get it right.")
				: B_TRANSLATE("Another read may get it right.");
			break;
		case ADVICE_RECOVER:
			head = plural(unverified, B_TRANSLATE("%d track didn't verify."),
				B_TRANSLATE("%d tracks didn't verify."));
			sub = B_TRANSLATE("Recover rereads the doubtful spots many times, for up to 10 "
				"minutes.");
			break;
		case ADVICE_READ_WITHOUT_ERRORS:
			head = B_TRANSLATE("Read without errors.");
			sub = facts.databasesKnowDisc
				? B_TRANSLATE("None of the tracks match a database, which is probably another "
					"pressing than theirs. Careful reading found no errors.")
				: facts.databasesAnswered
				? B_TRANSLATE("No database knows this disc. Careful reading found no errors.")
				: B_TRANSLATE("Not checked against a database. Careful reading found no errors.");
			break;
		case ADVICE_UNCHECKED:
			head = facts.databasesKnowDisc
				? B_TRANSLATE("None of the tracks match a database, which is probably another "
					"pressing than theirs.")
				: facts.databasesAnswered ? B_TRANSLATE("No database knows this disc.")
				: B_TRANSLATE("Couldn't check against a database.");
			sub = B_TRANSLATE("The drive reported no errors. A careful read can check the "
				"audio by reading it twice.");
			break;
		default:
			return false;
	}
	if (!fLibrarySummary.IsEmpty() && !fBannerRecords.empty())
		tip << B_TRANSLATE("In your library: ") << fLibrarySummary;
	fNoticeText->SetText(head);
	fNoticeText->SetToolTip(tip.String());
	fNoticeSub->SetText(sub);
	fNoticeSub->SetToolTip(tip.String());

	// the buttons, in the order ChooseAdvice gave them
	fAdviceActions = advice.actions;
	const int32 gaps = _LibraryGaps();
	for (int32 slot = 0; slot < 3; slot++) {
		BButton* button = fAdviceButton[slot];
		BString label, hint;
		if (slot < (int32)advice.actions.size()) {
			switch (advice.actions[slot]) {
				case ACTION_TRY_HERE:
					label = B_TRANSLATE("Try in this drive");
					hint = B_TRANSLATE("Reads the tracks that didn't verify in this drive and "
						"combines what it sees with what the other drives saw.");
					break;
				case ACTION_TRY_CAREFUL_HERE:
					label = B_TRANSLATE("Try careful reading here");
					hint = B_TRANSLATE("Reads the tracks that didn't verify again in this drive, "
						"comparing two reads of each.");
					break;
				case ACTION_CHECK_CAREFUL:
					label = B_TRANSLATE("Check by careful reading");
					hint = B_TRANSLATE("Reads the whole disc again, comparing two reads of each "
						"track, and replaces the files.");
					break;
				case ACTION_ANOTHER_DRIVE:
					label = B_TRANSLATE("Another drive" B_UTF8_ELLIPSIS);
					hint = B_TRANSLATE("Moves the disc to another drive that hasn't read these "
						"tracks yet.");
					break;
				case ACTION_SHOW_FOLDER:
					label = B_TRANSLATE("Show folder");
					hint = B_TRANSLATE("Opens the album's folder in Tracker.");
					break;
				case ACTION_RIP_MISSING:
				case ACTION_RIP_UNVERIFIED:
					label.SetToFormat(B_TRANSLATE("Rip the %d missing or unverified"), (int)gaps);
					hint = B_TRANSLATE("Reads only the tracks the library lacks, or has but "
						"couldn't verify, and replaces those files.");
					break;
				case ACTION_RIP_FORMAT:
					label.SetToFormat(B_TRANSLATE("Rip as %s"), fLibraryMissingNames.String());
					hint = B_TRANSLATE("Rips the disc again for the format that isn't there. "
						"Files that exist can be kept.");
					break;
				case ACTION_RIP_WHOLE:
					label = B_TRANSLATE("Rip the whole disc");
					break;
				case ACTION_REDO_PROBLEM:
					label.SetToFormat(B_TRANSLATE("Redo problem tracks (%d)"),
						(int)fAsk.troubled.size());
					hint = B_TRANSLATE("Reads only the tracks that didn't verify again with "
						"Careful reading, which compares two reads. It replaces their files.");
					break;
				case ACTION_RECOVER:
					label.SetToFormat(B_TRANSLATE("Recover (%d)"), facts.afterRip
						? (int)fAsk.troubled.size() : (int)fBannerRecords.size());
					hint = B_TRANSLATE("Reads the doubtful spots again and again, and keeps the "
						"readings the databases agree with. It can take 10 minutes.");
					break;
				case ACTION_RETRY_ENCODES:
					label = B_TRANSLATE("Retry failed encodes");
					hint = B_TRANSLATE("Encodes the failed files again from the audio that was "
						"kept, without reading the disc.");
					break;
			}
		}
		button->SetLabel(label.String());
		button->SetToolTip(hint.IsEmpty() ? NULL : hint.String());
		TightenButton(button);
		const bool wanted = !label.IsEmpty();
		if (wanted && button->IsHidden(button))
			button->Show();
		else if (!wanted && !button->IsHidden(button))
			button->Hide();
	}
	// More: a different copy of the disc, or forget what was learned; only with notes about it
	const bool more = advice.more && !fBannerRecords.empty();
	if (more && fAdviceMore->IsHidden(fAdviceMore))
		fAdviceMore->Show();
	else if (!more && !fAdviceMore->IsHidden(fAdviceMore))
		fAdviceMore->Hide();
	fNotice->InvalidateLayout();
	if (fNotice->IsHidden(fNotice))
		fNotice->Show();
	return true;
}


// What is happening while a disc goes on to its next step by itself, in the strip's place.
void
DiscPanel::_ShowChainBanner()
{
	fAdviceAfterRip = false;
	fAdviceActions.clear();
	fNoticeText->SetText(fChainHead);
	fNoticeText->SetToolTip((const char*)NULL);
	fNoticeSub->SetText(fChainSub);
	fNoticeSub->SetToolTip((const char*)NULL);
	for (int32 slot = 0; slot < 3; slot++) {
		if (!fAdviceButton[slot]->IsHidden(fAdviceButton[slot]))
			fAdviceButton[slot]->Hide();
	}
	if (!fAdviceMore->IsHidden(fAdviceMore))
		fAdviceMore->Hide();
	fNotice->InvalidateLayout();
	if (fNotice->IsHidden(fNotice))
		fNotice->Show();
}


void
DiscPanel::_HideNotice()
{
	fAdviceActions.clear();
	if (fNotice != NULL && !fNotice->IsHidden(fNotice))
		fNotice->Hide();
}


void
DiscPanel::_HideRecordBanner()
{
	_HideNotice();
	fBannerRecords.clear();
}


// What is known of the disc as it goes in: its library files and the notes of earlier tries.
void
DiscPanel::_ShowRecordBanner()
{
	_UpdateAdvice(false);
}


// Shift extends from the last track clicked, Command or Control flips one track.
void
DiscPanel::_ClickTrack(int32 index, int modifiersNow)
{
	if (fRipThread >= 0)
		return;
	_ForgetDone();
	std::vector<bool> chosen;
	for (const Track& track : fAlbum.tracks)
		chosen.push_back(track.selected);
	bool byDefault = fByDefault;
	const ClickKind kind = (modifiersNow & B_SHIFT_KEY) != 0 ? CLICK_RANGE
		: (modifiersNow & (B_COMMAND_KEY | B_CONTROL_KEY)) != 0 ? CLICK_TOGGLE : CLICK_PLAIN;
	ApplyTrackClick(chosen, byDefault, fAnchor, index, kind);
	_ChooseTracks(chosen, byDefault);
}


void
DiscPanel::_ChooseTracks(const std::vector<bool>& chosen, bool byDefault)
{
	fByDefault = byDefault;
	if (fByDefault)
		fAnchor = -1;
	for (size_t i = 0; i < chosen.size() && i < fAlbum.tracks.size(); i++)
		fAlbum.tracks[i].selected = chosen[i];
	for (size_t i = 0; i < fRows.size(); i++)
		_UpdateRow(i);
	if (fCheckColumn != NULL)
		fCheckColumn->SetByDefault(fByDefault);
	fTracks->Invalidate();
	_UpdateControls();
}


void
DiscPanel::SelectAllTracks()
{
	if (fRipThread >= 0)
		return;
	_ForgetDone();
	_ChooseTracks(std::vector<bool>(fAlbum.tracks.size(), true), false);
}


// The menu on a track: which tracks to rip.
bool
DiscPanel::TrackMenuAt(BPoint screen)
{
	if (fTracks == NULL || fTracks->IsHidden() || fRipThread >= 0 || fRows.empty())
		return false;
	BView* list = fTracks->ScrollView();
	BPoint where = list->ConvertFromScreen(screen);
	if (!list->Bounds().Contains(where))
		return false;
	int32 index = -1;
	for (size_t i = 0; i < fRows.size(); i++) {
		BRect rect;
		if (fTracks->GetRowRect(fRows[i], &rect) && rect.Contains(where))
			index = i;
	}
	if (index < 0)
		return false;
	BPopUpMenu* menu = new BPopUpMenu("track", false, false);
	const int32 kinds[] = { kMsgTrackOnly, kMsgTrackAllBut, kMsgSelectAllTracks, 0,
		kMsgRecoverTrack, kMsgSubstitute };
	const char* labels[] = { B_TRANSLATE("Only this track"), B_TRANSLATE("All except this track"),
		B_TRANSLATE("Select all tracks"), "", B_TRANSLATE("Recover this track"),
		B_TRANSLATE("Use another release's copy" B_UTF8_ELLIPSIS) };
	for (int k = 0; k < 6; k++) {
		if (kinds[k] == 0) {
			menu->AddSeparatorItem();
			continue;
		}
		BMessage* message = new BMessage(kinds[k]);
		message->AddInt32("index", index);
		BMenuItem* item = new BMenuItem(labels[k], message);
		item->SetTarget(this);
		menu->AddItem(item);
	}
	menu->Go(screen, true, true, true);
	return true;
}


void
DiscPanel::_UpdateRow(int32 index)
{
	// the list can be rebuilt (a disc taken out, another read) while a rip's last messages come in
	if (index < 0 || index >= (int32)fAlbum.tracks.size() || index >= (int32)fRows.size()
			|| fRows[index] == NULL)
		return;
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
DiscPanel::_SelectedTrack() const
{
	BRow* row = fTracks->CurrentSelection();
	for (size_t i = 0; row != NULL && i < fRows.size(); i++) {
		if (fRows[i] == row)
			return i;
	}
	return -1;
}


void
DiscPanel::_OpenTrackWindow()
{
	if (_SelectedTrack() < 0)
		return;
	if (fTrackWindow->IsHidden()) {
		if (fTrackWindow->Frame().left < 1)
			fTrackWindow->MoveTo(Window()->Frame().left + 60, Window()->Frame().top + 100);
		fTrackWindow->Show();
	}
	fTrackWindow->Activate();
}


void
DiscPanel::_StepTrack(int32 step)
{
	int32 index = _SelectedTrack() + step;
	if (index < 0 || index >= (int32)fRows.size())
		return;
	fTracks->DeselectAll();
	fTracks->AddToSelection(fRows[index]);
	fTracks->ScrollTo(fRows[index]);
	// choosing a row in code sends no selection message
	_ShowTrack();
	_UpdatePreview();
}


void
DiscPanel::_ShowTrack()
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
DiscPanel::_SelectCover(const BString& releaseID)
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
DiscPanel::_StepCover(int32 step)
{
	int32 count = fCovers.size();
	if (count == 0 || fRipThread >= 0)
		return;
	int32 next = fCover < 0 ? 0 : (fCover + step + count) % count;
	fCoverPinned = true;
	_SelectCover(fCovers[next]);
}


void
DiscPanel::_ShowCover(const BString& path)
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
DiscPanel::_RebuildCovers()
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
	// the largest first, whichever source it came from; the rest keep their order. A disc's front
	// is square, so a tall or wide picture (a cassette's, a booklet page) comes after those
	auto area = [&](const BString& id) {
		int32 width, height;
		return KnownCoverSize(id, width, height) ? (int64)width * height : (int64)0;
	};
	auto square = [&](const BString& id) {
		int32 width, height;
		if (!KnownCoverSize(id, width, height) || width <= 0)
			return false;
		return abs(width - height) * 100 <= std::max(width, height) * 8;
	};
	std::stable_sort(fCovers.begin(), fCovers.end(), [&](const BString& a, const BString& b) {
		if (square(a) != square(b))
			return square(a);
		return area(a) > area(b);
	});
	std::vector<BString> unmeasured;
	for (const BString& id : fCovers) {
		int32 width, height;
		if (KnownCoverSize(id, width, height)) {
			if (width > 0) {
				BString size;
				size.SetToFormat("%d\xC3\x97%d", (int)width, (int)height);
				fCoverLabels[id] = BString(fCoverLabels[id]) << " \xC2\xB7 " << size;
			}
		} else if (!id.StartsWith("/"))
			unmeasured.push_back(id);
		else {
			// a picture already on disk is measured at once
			int32 w = 0, h = 0;
			CoverPixelSize(id, w, h);
			BAutolock lock(sCoverSizeLock);
			sCoverSizes[id.String()] = { w, h };
		}
	}
	if (!unmeasured.empty() && !fCoverProbing) {
		fCoverProbing = true;
		StartThread(CoverProbeThread, "cover sizes", new CoverProbe{ BMessenger(this),
			fScanGeneration, unmeasured });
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
DiscPanel::_ChooseDefaultCover()
{
	if (fCoverPinned)
		return;
	// the cover chosen when the disc was last ripped, once it is among those on offer
	if (!fSavedCover.IsEmpty()
			&& std::find(fCovers.begin(), fCovers.end(), fSavedCover) != fCovers.end()) {
		if (fSavedCover != fCoverID)
			_SelectCover(fSavedCover);
		fCoverPinned = true;
		_UpdateControls();
		return;
	}
	// the largest picture, whichever match or source it belongs to
	BString want;
	if (!fCovers.empty())
		want = fCovers.front();
	if (want != fCoverID)
		_SelectCover(want);
	_UpdateControls();
}


void
DiscPanel::_ApplyCoverHits(const BMessage* found)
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
DiscPanel::_FindMoreCovers()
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
DiscPanel::_LoadCredits()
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
DiscPanel::_CreditsLoaded(BMessage* message)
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
DiscPanel::_RowFormat(int32 row) const
{
	return row == 0 ? fSettings.lossyFormat : fSettings.losslessFormat;
}


// What a rip will save, from the choices in Preferences.
void
DiscPanel::_UpdateSummary()
{
	BString text;
	auto add = [&](const BString& part) {
		if (!text.IsEmpty())
			text << "  ·  ";
		text << part;
	};
	for (int32 row = kRows - 1; row >= 0; row--) {
		if (fEnabled[row]->Value() != B_CONTROL_ON)
			continue;
		BString part(FormatName(_RowFormat(row)));
		if (row == 0) {
			BMenuItem* marked = fQuality->Menu()->FindMarked();
			if (marked != NULL)
				part << " " << marked->Label();
		}
		add(part);
	}
	if (fWav->Value() == B_CONTROL_ON)
		add("WAV");
	if (fImage->Value() == B_CONTROL_ON)
		add(B_TRANSLATE("whole-disc image"));
	if (text.IsEmpty())
		text = B_TRANSLATE("Nothing is chosen to save. Click to choose.");
	else
		text.Prepend(BString(B_TRANSLATE("Saving: ")));
	if (text != fSummary->Text())
		fSummary->SetText(text);
}


void
DiscPanel::_FillQualities()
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
DiscPanel::_UpdateFolders()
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
DiscPanel::_UpdatePreview()
{
	BAutolock trackLock(fTrackWindow);
	_UpdateSummary();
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
DiscPanel::_UpdateControls()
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
	formats = formats || fImage->Value() == B_CONTROL_ON || fWav->Value() == B_CONTROL_ON;
	// the image holds the whole disc, so with nothing else on, no track needs to be ticked
	tracks = tracks || (fImage->Value() == B_CONTROL_ON && fEnabled[0]->Value() != B_CONTROL_ON
		&& fEnabled[1]->Value() != B_CONTROL_ON);
	fImage->SetEnabled(!ripping);
	fWav->SetEnabled(!ripping);
	_UpdateSummary();

	fSourceMenu->SetEnabled(!ripping && disc);
	// Eject, or Load for an empty drive with its tray out, if that drive can pull it in
	bool load = !disc && fTray == TRAY_OPENED && fCanClose;
	bool mount = !disc && fTray == TRAY_HAS_DISC;
	fEjectButton->SetLabel(mount ? B_TRANSLATE("Mount")
		: load ? B_TRANSLATE("Load") : B_TRANSLATE("⏏ Eject"));
	fEjectButton->SetEnabled(!ripping && !fDriveChoice.IsEmpty()
		&& (disc || fTray != TRAY_OPENED || fCanClose));
	// the Disc menu belongs to the tab in front
	if (fSelected) {
		BMenuItem* eject = Window()->KeyMenuBar()->FindItem(kMsgEjectDisc);
		if (eject != NULL)
			eject->SetEnabled(!ripping && disc);
		BMenuItem* lookUp = Window()->KeyMenuBar()->FindItem(kMsgLookUpAgain);
		if (lookUp != NULL)
			lookUp->SetEnabled(!ripping);
		BMenuItem* forget = Window()->KeyMenuBar()->FindItem(kMsgForgetSaved);
		if (forget != NULL)
			forget->SetEnabled(!ripping && fSaved.valid);
		BMenuItem* retry = Window()->KeyMenuBar()->FindItem(kMsgRetryEncodes);
		if (retry != NULL)
			retry->SetEnabled(!ripping && disc && !fRetry.empty() && fRetryDisc == fDisc.id);
	}
	fPreviousMatch->SetEnabled(!ripping && fMatches.size() > 1);
	fNextMatch->SetEnabled(!ripping && fMatches.size() > 1);
	// a lone cover is only somewhere to go when another picture is showing
	for (BTextControl* control : { fArtist, fTitle, fYear, fReleased, fGenre, fDiscNumber,
			fDiscCount, fTrackTitle, fTrackArtist, fTrackComposer })
		control->SetEnabled(!ripping && disc);
	fGenrePick->SetEnabled(!ripping && disc);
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
	int32 chosenCount = 0;
	for (const Track& track : fAlbum.tracks)
		chosenCount += track.selected ? 1 : 0;
	BString ripLabel(B_TRANSLATE("Rip"));
	if (chosenCount > 0 && (fByDefault || chosenCount == (int32)fAlbum.tracks.size()))
		ripLabel = B_TRANSLATE("Rip whole album");
	else if (chosenCount == 1)
		ripLabel = B_TRANSLATE("Rip 1 track");
	else if (chosenCount > 1)
		ripLabel.SetToFormat(B_TRANSLATE("Rip %d tracks"), (int)chosenCount);
	fRip->SetLabel(ripping ? B_TRANSLATE("Ripping" B_UTF8_ELLIPSIS)
		: fRipDone ? B_TRANSLATE("Rip again") : ripLabel.String());
}


void
DiscPanel::_ChooseFolder(int32 format)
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
DiscPanel::_SetFolder(int32 format, const entry_ref& ref)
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
DiscPanel::_HandleDrop(BMessage* message)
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
DiscPanel::_PrepareFolders(const RipJob& job)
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
DiscPanel::_ShowLibrary()
{
	if (!fShared.library.IsValid()) {
		LibraryWindow* window = new LibraryWindow(fShared.window, fSettings.skippedDrives);
		fShared.library = BMessenger(window);
		window->Show();
	}
	fShared.library.SendMessage(kMsgLibraryShow);
}


// Building the window takes most of a second, so it is built on another thread as the app
// starts and kept (hidden when closed) for the next time.
struct PreferencesBuild {
	BMessenger	target;
	bool		welcome;
	BMessage	offsets;
	BMessage	names;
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
		build->offsets, build->names, build->sources, build->warmUpChoices, build->warmUp, build->careful);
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
DiscPanel::_BuildPreferences(bool welcome)
{
	if (fShared.preferences.IsValid() || fShared.preferencesBuilding)
		return;
	fShared.preferencesBuilding = true;
	// each drive's eject choice rides with its warm-up one, as "eject:" and the drive's name
	BMessage merged(fSettings.driveWarmUp);
	merged.AddBool("eject default", fSettings.ejectWhenDone);
	char* driveName;
	type_code driveType;
	for (int32 i = 0; fSettings.driveEject.GetInfo(B_BOOL_TYPE, i, &driveName, &driveType) == B_OK;
			i++) {
		BString key = BString("eject:") << driveName;
		merged.RemoveName(key.String());
		merged.AddBool(key.String(), fSettings.driveEject.GetBool(driveName, true));
	}
	for (int32 i = 0; fSettings.driveSpeed.GetInfo(B_INT32_TYPE, i, &driveName, &driveType) == B_OK;
			i++)
		merged.AddInt32((BString("speed:") << driveName).String(),
			fSettings.driveSpeed.GetInt32(driveName, 0));
	for (int32 i = 0;
			fSettings.driveCalibration.GetInfo(B_STRING_TYPE, i, &driveName, &driveType) == B_OK;
			i++)
		merged.AddString((BString("calib:") << driveName).String(),
			fSettings.driveCalibration.GetString(driveName, ""));
	PreferencesBuild* build = new PreferencesBuild{ fShared.window, welcome,
		fSettings.driveOffsets, fSettings.driveNames, fSettings.offsetSources, merged,
		fSettings.warmUp, fSettings.carefulRead };
	StartThread(BuildPreferencesThread, "build preferences", build);
}


void
DiscPanel::_ShowPreferences(bool welcome)
{
	if (!fShared.preferences.IsValid()) {
		// still being built: it opens the moment it is ready
		fShared.preferencesWanted = true;
		_BuildPreferences(welcome);
		return;
	}
	_SendPreferences();
	fShared.preferences.SendMessage(kMsgPrefsShow);
}


void
DiscPanel::_SendPreferences()
{
	if (!fShared.preferences.IsValid())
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
	message.AddBool("replay gain", fSettings.replayGain);
	message.AddBool("both names", fSettings.bothNames);
	message.AddBool("accuraterip", fSettings.checkAccurateRip);
	message.AddBool("ctdb", fSettings.checkCTDB);
	message.AddBool("ctdb repair", fSettings.repairCTDB);
	message.AddBool("recheck unverified", fSettings.recheckUnverified);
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
	message.AddInt32("drive count", fShared.driveCount);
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
	message.AddBool("use genre list", UseGenreList());
	message.AddBool("check updates", fSettings.checkUpdates);
	message.AddBool("use folder cover", fSettings.useFolderCover);
	message.AddString("discogs token", fSettings.discogsToken);
	message.AddInt32("preferred cover", fSettings.preferredCover);
	fShared.preferences.SendMessage(&message);
}


void
DiscPanel::_ChooseLayoutFolder(uint32 what, const char* label)
{
	delete fLayoutPanel;
	BMessage message(what);
	BMessenger target(this);
	fLayoutPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL, B_DIRECTORY_NODE, false,
		&message);
	// it starts at the library, or at home, rather than wherever it was last: the folder that
	// holds every format's folder
	entry_ref start;
	BString where;
	for (int32 format = 0; format < FORMAT_IMAGE; format++) {
		const BString& folder = fSettings.formats[format].folder;
		if (folder.IsEmpty())
			continue;
		if (where.IsEmpty()) {
			where = folder;
			continue;
		}
		// the folders the two paths share, whole names only
		int32 same = 0, i = 0;
		while (i < where.Length() && i < folder.Length() && where[i] == folder[i]) {
			if (where[i] == '/')
				same = i;
			i++;
		}
		// one folder inside the other is the shared one itself
		if ((i == where.Length() && i < folder.Length() && folder[i] == '/')
				|| (i == where.Length() && i == folder.Length()))
			same = i;
		where.Truncate(same > 0 ? same : 1);
	}
	if (where.IsEmpty() || get_ref_for_path(where.String(), &start) != B_OK) {
		BPath home;
		find_directory(B_USER_DIRECTORY, &home);
		get_ref_for_path(home.Path(), &start);
	}
	fLayoutPanel->SetPanelDirectory(&start);
	fLayoutPanel->SetButtonLabel(B_DEFAULT_BUTTON, label);
	fLayoutPanel->Show();
}


void
DiscPanel::_CopyLayout(const entry_ref& ref)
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
DiscPanel::_ApplyLayoutBelow(const entry_ref& ref)
{
	BEntry entry(&ref, true);
	BPath path(&entry);
	fStatus->SetText(B_TRANSLATE("Looking for album folders" B_UTF8_ELLIPSIS));
	StartThread(LayoutThread, "find albums", new LayoutRequest{ BMessenger(this), path.Path(),
		std::vector<BString>(), BMessage(), false });
}


bool
DiscPanel::_CheckTools(const RipJob& job)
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
DiscPanel::_CheckIndexes(const RipJob& job)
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
DiscPanel::_StartRip()
{
	if (fRipThread >= 0 || fAlbum.tracks.empty())
		return;
	_HideRecordBanner();
	_ReadFields();
	_ApplyArtistChange();

	// Haiku renames tracks once it has looked a disc up, so refresh the paths
	Disc current;
	if (!fRetrying) {
		if (FindDisc(current, fDisc.device) != B_OK || current.id != fDisc.id) {
			_Scan();
			return;
		}
		for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
			fAlbum.tracks[i].path = current.info.tracks[i].path;
			fAlbum.tracks[i].startFrame = current.info.tracks[i].startFrame;
		}
	}

	_SaveDecisions();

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
	job.recover = fRecoverNext && again;
	fRipRecovering = job.recover;
	job.keepMetadata = again;
	// the rest of the disc may be known to verify even when only a few tracks are ripped now
	job.pressingKnown = !fLibraryGood.empty();
	for (const Track& track : fAlbum.tracks) {
		TrackRecord known;
		if (!job.pressingKnown && !fDisc.id.IsEmpty() && LoadRecord(fDisc.id, track.number, known))
			job.pressingKnown = true;
	}
	// ripping the whole disc is a new session unless an earlier try is being added to
	bool wholeDisc = true;
	for (const Track& track : job.album.tracks)
		wholeDisc = wholeDisc && track.selected;
	bool clearRecords = false;
	if (wholeDisc && !again && !fRetrying && !fDisc.id.IsEmpty()) {
		if (!fSessionDecided && !fRipScripted) {
			std::set<int32> kept;
			std::vector<BString> drives;
			for (size_t t = 0; t < fAlbum.tracks.size(); t++) {
				TrackRecord record;
				if (!LoadRecord(fDisc.id, fAlbum.tracks[t].number, record))
					continue;
				kept.insert(t);
				for (const BString& drive : record.drives) {
					if (std::find(drives.begin(), drives.end(), drive) == drives.end())
						drives.push_back(drive);
				}
			}
			if (!kept.empty()) {
				BString here(fDriveModel);
				const int32 comma = here.FindFirst(", firmware");
				if (comma >= 0)
					here.Truncate(comma);
				const bool triedHere = std::find(drives.begin(), drives.end(), here)
					!= drives.end();
				fSessionTracks = kept;
				BString text;
				const bool oneTrack = kept.size() == 1;
				text.SetToFormat(oneTrack ? B_TRANSLATE("%d track of this disc didn't verify in "
					"an earlier try ") : B_TRANSLATE("%d tracks of this disc didn't verify in "
					"an earlier try "), (int)kept.size());
				BString readBy;
				readBy.SetToFormat(drives.size() == 1 ? (oneTrack
					? B_TRANSLATE("(%d drive has read it).") : B_TRANSLATE("(%d drive has read them)."))
					: (oneTrack ? B_TRANSLATE("(%d drives have read it).")
					: B_TRANSLATE("(%d drives have read them).")), (int)drives.size());
				text << readBy;
				text << " ";
				// a replacement or a polished disc in the same drive reads fresh, so the tracks
				// are offered either way
				if (triedHere) {
					text << B_TRANSLATE("This drive has read them before. Rip only those "
						"tracks (for a replacement or polished disc), or the whole disc again?");
				} else {
					text << B_TRANSLATE("Rip only those tracks here, adding to what the other "
						"drives saw, or rip the whole disc again?");
				}
				BAlert* alert = new BAlert("session", text, B_TRANSLATE("Cancel"),
					B_TRANSLATE("Rip the whole disc again"), B_TRANSLATE("Rip only those tracks"),
					B_WIDTH_AS_USUAL, B_OFFSET_SPACING, B_WARNING_ALERT);
				alert->SetShortcut(0, B_ESCAPE);
				alert->Go(new BInvoker(new BMessage(kMsgSessionAnswer), BMessenger(this)));
				return;
			}
		}
		clearRecords = true;
		// the library may hold most of the disc already: say so, rather than doing it all again
		const int32 gaps = _LibraryGaps();
		if (!fLibraryDecided && !fRipScripted && !fLibraryGood.empty() && gaps > 0) {
			int32 total = 0;
			for (const Track& track : fAlbum.tracks)
				total += track.number >= fDisc.firstTrack ? 1 : 0;
			BString text, those;
			text.SetToFormat(B_TRANSLATE("%d of %d tracks are already in your library and "
				"verified. Rip only the %d that are missing or didn't verify, or rip the whole "
				"disc again?"), (int)fLibraryGood.size(), (int)total, (int)gaps);
			those.SetToFormat(B_TRANSLATE("Rip only those %d"), (int)gaps);
			BAlert* alert = new BAlert("library", text, B_TRANSLATE("Cancel"),
				B_TRANSLATE("Rip the whole disc again"), those.String(), B_WIDTH_AS_USUAL,
				B_OFFSET_SPACING, B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			alert->Go(new BInvoker(new BMessage(kMsgLibraryAnswer), BMessenger(this)));
			return;
		}
		fLibraryDecided = false;
		fSessionDecided = false;
	}
	// reads of a drive whose offset isn't set can't be lined up with the others'
	if (job.recover && knownDrive && !fSettings.driveOffsets.HasInt32(ripDrive.Name())) {
		(new BAlert("offset", B_TRANSLATE("This drive's offset isn't set, so what it reads "
			"can't be combined with the other drives' reads. Set it in Preferences > Drive "
			"(Look up & apply), then try again."), B_TRANSLATE("OK")))->Go(NULL);
		fAgain.clear();
		fRecoverNext = false;
		return;
	}
	job.careful = (fCareful->Value() == B_CONTROL_ON || (again && !fPlainNext)) && !job.recover;
	job.warmUp = fSettings.WarmUpFor(driveName);
	job.readSpeed = fSettings.SpeedFor(driveName);
	fRipSpeed = job.readSpeed;
	job.cueSheet = fSettings.cueSheet;
	job.albumLog = fSettings.albumLog;
	job.extraTags = fSettings.extraTags;
	job.replayGain = fSettings.replayGain;
	job.bothNames = fSettings.bothNames;
	job.checkAccurateRip = fSettings.checkAccurateRip && !fRetrying;
	job.checkCTDB = fSettings.checkCTDB && !fRetrying;
	job.repairCTDB = fSettings.repairCTDB && job.checkCTDB;
	job.replace = again || fRetrying;
	if (fRetrying)
		job.cueSheet = false;	// the first rip's is right, and this one has only some tracks
	if ((job.directRead || job.careful || job.recover) && knownDrive)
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
		fRipDriveLabel = job.driveName;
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
	if (fWav->Value() == B_CONTROL_ON) {
		Output output;
		output.format = FORMAT_WAV;
		output.folder = fSettings.formats[FORMAT_WAV].folder;
		output.names = fSettings.names;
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
	int32 wanted = 0;	// files this rip would write
	bool hasImage = false;
	for (const Track& track : job.album.tracks) {
		for (const Output& output : job.outputs) {
			BString path = OutputPath(job.album, track, output);
			if (output.format == FORMAT_IMAGE) {
				hasImage = true;
				continue;
			}
			if (!track.selected)
				continue;
			wanted++;
			if (!BEntry(path.String()).Exists())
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
		text.SetToFormat(existing == 1 ? B_TRANSLATE("%d file already exists.")
			: B_TRANSLATE("%d files already exist."), (int)existing);
		if (foreign > 0) {
			BString note;
			note.SetToFormat(existing == 1 ? B_TRANSLATE("\n\nIt wasn't ripped by CD Masher.")
				: foreign == 1 ? B_TRANSLATE("\n\n%d of them wasn't ripped by CD Masher.")
				: B_TRANSLATE("\n\n%d of them weren't ripped by CD Masher."), (int)foreign);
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

	// "Skip them" when every file is already there leaves nothing to read: say so rather than
	// run an empty rip that reports success
	if (!fRetrying && !again && !job.replace && !hasImage && wanted > 0 && existing == wanted) {
		const char* none = B_TRANSLATE("Nothing to rip: every file already exists. "
			"Choose Replace to rip them again.");
		if (fScripted) {
			fStatus->SetFont(be_plain_font);
			fStatus->SetText(none);
		} else
			(new BAlert("nothing", none, B_TRANSLATE("OK")))->Go(NULL);
		return;
	}

	// only now, so cancelling the question about existing files leaves the notes as they were
	if (clearRecords)
		RemoveDiscRecords(fDisc.id);
	if (!fAlbum.releaseID.IsEmpty())
		fSettings.SetChosenRelease(fDisc.id, fAlbum.releaseID);
	for (const Output& output : job.outputs)
		fSettings.formats[output.format].volume = VolumeName(output.folder);
	_SaveSettings();

	// drives that share a controller with the disk being saved to take turns
	fBusHeld = -1;
	if (!fRetrying) {
		const int bus = BusOf(fDisc.device);
		bool shared = false;
		for (const Output& output : job.outputs) {
			BEntry entry(output.folder.String());
			entry_ref ref;
			fs_info info;
			if (bus >= 0 && entry.GetRef(&ref) == B_OK && fs_stat_dev(ref.device, &info) == B_OK
				&& BusOf(info.device_name) == bus)
				shared = true;
		}
		if (shared) {
			if (!TakeBus(bus, fDisc.device)) {
				fQueuedRip = true;
				fStatus->SetFont(be_plain_font);
				fStatus->SetText(B_TRANSLATE("Waiting for the other drive on this controller: "
					"it also holds the disk the files are saved to. This rip starts when that "
					"one is done."));
				_UpdateControls();
				return;
			}
			fBusHeld = bus;
		}
	}
	fQueuedRip = false;

	// claimed last, after every question; the rip thread releases it
	if (!fRetrying && !ClaimDrive(fDisc.device)) {
		if (fBusHeld >= 0)
			FreeBus(fBusHeld, fDisc.device);
		fBusHeld = -1;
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
		// a rip of only some tracks (a redo, a recovery, a choice) leaves the others' status
		// alone: it stays until the disc goes
		if (fStatuses.size() != fAlbum.tracks.size())
			fStatuses.assign(fAlbum.tracks.size(), "");
		for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
			if (i < job.album.tracks.size() && job.album.tracks[i].selected) {
				// not started yet: what it is waiting for
				fStatuses[i] = job.recover ? B_TRANSLATE("Waiting: Recover")
					: job.careful ? B_TRANSLATE("Waiting: careful read")
					: B_TRANSLATE("Waiting: read");
			}
			_UpdateRow(i);
		}
	}
	fProgress->SetTo(0);

	RipRequest* request = new RipRequest{ job, BMessenger(this), &fCancel, !fRetrying, fDisc.device };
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
	fLastProgress = system_time();
	fStalled = false;
	fSlowSince = 0;
	fFastSince = 0;
	fStruggleDismissed = false;
	_HideNotice();
	fRipThread = spawn_thread(RipThread, "ripper: disc reader", B_NORMAL_PRIORITY, request);

	resume_thread(fRipThread);
	_UpdateControls();
}


void
DiscPanel::_RipFinished(BMessage* message)
{
	fRipThread = -1;
	fChainNote = "";
	fChainHead = "";
	fChainSub = "";
	fSlowSince = 0;
	fFastSince = 0;
	if (fStruggle != NULL && !fStruggle->IsHidden(fStruggle))
		fStruggle->Hide();
	// the disc may have been taken out while this ran, and the events for that were ignored then;
	// the same disc put in another drive is mounted under the same name, so the name alone
	// doesn't say it is still here: the volume must be the one that was read
	if (fDisc.mountPoint.IsEmpty() || dev_for_path(fDisc.mountPoint.String()) < 0
			|| (fDiscDevice >= 0 && dev_for_path(fDisc.mountPoint.String()) != fDiscDevice))
		PostMessage(kMsgScan);
	if (fDisc.id == fShared.sentAway)
		fShared.sentAway = "";
	if (fBusHeld >= 0) {
		FreeBus(fBusHeld, fDisc.device);
		fBusHeld = -1;
		fShared.window.SendMessage(kMsgBusFree);
	}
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
	// how it went is the tooltip and the animation; the line shows the figures
	fStatus->SetFont(be_plain_font);
	fStatus->SetText(fStats->Text());
	fStatus->SetToolTip(summary.String());
	fLastRipDisc = fDisc.id;
	fOutcomeCurrent = true;
	fRipSession = true;
	if (succeeded)
		OfferBackup("CD Masher");
	fLastRipAlbum = fAlbum.title;
	fLastRip.SetToFormat("%s saved=%d failed=%d skipped=%d uncertain=%d accuraterip=%d/%d "
		"ctdb=%d/%d repaired=%d seconds=%d retryable=%d image=%s", canceled ? "stopped" : failed > 0 || uncertain > 0 ? "problems" : "done",
		(int)message->GetInt32("ok", 0), (int)failed, (int)message->GetInt32("skipped", 0),
		(int)uncertain, (int)fArVerified, (int)fArTotal, (int)fCtdbVerified, (int)fCtdbTotal, (int)fRepairedTracks,
		(int)(fRipTime / 1000000), (int)fRetry.size(),
		message->HasString("image") ? "yes" : "no");
	{
		// the history of each drive, to compare them later
		BString number;
		std::vector<std::pair<BString, BString>> facts;
		auto add = [&](const char* name, const BString& value) {
			facts.push_back({ BString(name), value });
		};
		auto count = [&](int32 value) { return BString() << (int)value; };
		auto real = [&](double value, const char* format) {
			BString text;
			text.SetToFormat(format, value);
			return text;
		};
		add("drive", fRipDriveLabel);
		add("speed set", fRipSpeed > 0 ? count(fRipSpeed) : BString("default"));
		add("careful", fRipCareful ? "yes" : "no");
		add("recover", fRipRecovering ? "yes" : "no");
		add("offset", count(fRipOffset));
		add("album", BString(fAlbum.artist) << " - " << fAlbum.title);
		add("disc", fDisc.id);
		add("tracks", count(fAlbum.tracks.size()));
		add("result", canceled ? "stopped" : failed > 0 ? "failed" : uncertain > 0 ? "uncertain"
			: "done");
		add("seconds", count(fRipTime / 1000000));
		add("max read x", real(fReadSpeed / (44100 * 4), "%.1f"));
		add("max encode x", real(fEncodeSpeed, "%.0f"));
		add("saved", count(message->GetInt32("ok", 0)));
		add("failed", count(failed));
		add("uncertain", count(uncertain));
		BString verified;
		verified.SetToFormat("%d/%d", (int)fArVerified, (int)fArTotal);
		add("accuraterip", verified);
		verified.SetToFormat("%d/%d", (int)fCtdbVerified, (int)fCtdbTotal);
		add("ctdb", verified);
		add("repaired", count(fRepairedTracks));
		LogDriveEvent("rip", facts);
	}
	if (succeeded)
		fProgress->SetTo(1);
	fRipDone = succeeded;
	if (canceled) {
		// tracks that were still in progress say nothing; finished ones keep their word
		const BString finished[] = { B_TRANSLATE("Done"), B_TRANSLATE("Failed"),
			B_TRANSLATE("Uncertain"), B_TRANSLATE("Skipped"), B_TRANSLATE("AccurateRip ✔"),
			B_TRANSLATE("CTDB ✔"), B_TRANSLATE("Repaired ✔"), B_TRANSLATE("Read cleanly"),
			B_TRANSLATE("Read with trouble"), B_TRANSLATE("AccurateRip: mismatch") };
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

	std::set<int32> troubled;
	int32 index;
	for (int32 i = 0; message->FindInt32("troubled", i, &index) == B_OK; i++)
		troubled.insert(index);
	// a careful read that still didn't match AccurateRip can be settled by rereading
	std::set<int32> unmatched;
	int32 unmatchedNumber;
	for (int32 i = 0; message->FindInt32("ar mismatch", i, &unmatchedNumber) == B_OK; i++) {
		for (size_t t = 0; t < fAlbum.tracks.size(); t++) {
			if (fAlbum.tracks[t].number == unmatchedNumber)
				unmatched.insert(t);
		}
	}
	std::set<int32> doubtful = troubled;
	doubtful.insert(unmatched.begin(), unmatched.end());
	// tracks that don't match what several other rips of their pressing have, on a disc whose
	// other tracks do, were probably misread without the drive noticing: read them again
	// carefully at once, as one try; after that the usual questions are asked
	std::set<int32> autoRedo;
	int32 redoNumber;
	for (int32 i = 0; message->FindInt32("auto redo", i, &redoNumber) == B_OK; i++) {
		for (size_t t = 0; t < fAlbum.tracks.size(); t++) {
			if (fAlbum.tracks[t].number == redoNumber)
				autoRedo.insert(t);
		}
	}
	// a disc being tried in a drive: what follows this read. The tracks that were tried are in
	// doubt until a database vouches for them, however cleanly this drive read them: other drives
	// found them doubtful
	std::set<int32> vouched;
	for (const Track& track : fAlbum.tracks) {
		if (fLibraryGood.count(track.number) > 0)
			vouched.insert(track.number);
	}
	if (fRecoveryChain && !canceled && !fRipScripted) {
		for (int32 index : fRipped) {
			if (_TrackVerified(index))
				vouched.insert(fAlbum.tracks[index].number);
			else
				doubtful.insert(index);
		}
	}
	int32 discTracks = 0;
	for (const Track& track : fAlbum.tracks)
		discTracks += track.number >= fDisc.firstTrack ? 1 : 0;
	// a database that vouches for less than half of the disc can't judge the rest: an entry
	// for another pressing says nothing about a misread
	const bool databaseKnows = (fArState == 3 || fCtdbState == 3)
		&& (int32)vouched.size() * 2 >= discTracks;
	const ChainStep step = fRecoveryChain
		? ChainNextStep(fChainDriveHadRead, databaseKnows, message->GetBool("careful", false))
		: CHAIN_END;
	if (step == CHAIN_CAREFUL && !canceled && !fRipScripted)
		autoRedo.insert(doubtful.begin(), doubtful.end());
	if (!autoRedo.empty() && !canceled && !fRipScripted && !message->GetBool("careful", false)
			&& !(fRecoveryChain && step == CHAIN_RECOVER) && fRipThread < 0) {
		int32 reading = 0, readingNumber;
		for (int32 i = 0; message->FindInt32("auto redo reading", i, &readingNumber) == B_OK; i++)
			reading++;
		BString text;
		if (reading == (int32)autoRedo.size()) {
			text.SetToFormat(autoRedo.size() == 1 ? B_TRANSLATE("The drive had trouble with %d "
				"track: reading again, carefully.") : B_TRANSLATE("The drive had trouble with %d "
				"tracks: reading again, carefully."), (int)autoRedo.size());
		} else {
			text.SetToFormat(autoRedo.size() == 1 ? B_TRANSLATE("%d track needs another look: "
				"reading again, carefully.") : B_TRANSLATE("%d tracks need another look: reading "
				"again, carefully."), (int)autoRedo.size());
		}
		fStatus->SetFont(be_plain_font);
		fStatus->SetText(text);
		fChainNote = text;
		{
			BString head;
			head.SetToFormat(reading == (int32)autoRedo.size()
				? (autoRedo.size() == 1 ? B_TRANSLATE("The drive had trouble with %d track.")
					: B_TRANSLATE("The drive had trouble with %d tracks."))
				: (autoRedo.size() == 1 ? B_TRANSLATE("%d track needs another look.")
					: B_TRANSLATE("%d tracks need another look.")), (int)autoRedo.size());
			fChainHead = head;
			fChainSub = autoRedo.size() == 1
				? B_TRANSLATE("Reading it again, carefully: it is read twice and the two reads "
					"are compared.")
				: B_TRANSLATE("Reading them again, carefully: each is read twice and the two "
					"reads are compared.");
		}
		fAgain = autoRedo;
		fRecoverNext = false;
		PostMessage(kMsgRipAgain);
		return;
	}

	// nothing on the disc matched, but the audio lines up with a record when moved: if the drive's
	// offset wasn't taken from AccurateRip's list, it may simply be wrong
	if (message->GetBool("offset hint valid", false) && !canceled && !fRipScripted
			&& !fDriveModel.IsEmpty()
			&& !BString(fSettings.offsetSources.GetString(fDriveModel, "")).StartsWith("from AccurateRip")) {
		fOffsetHint = message->GetInt32("offset hint", 0);
		BString text;
		text.SetToFormat(B_TRANSLATE("None of the tracks matched AccurateRip, but their audio "
			"lines up with its records when moved by %d samples. This drive's offset (%+d) "
			"may be off by that much. Use %+d, then rip again?"), (int)fOffsetHint,
			(int)fRipOffset, (int)(fRipOffset + fOffsetHint));
		BAlert* alert = new BAlert("offset", text, B_TRANSLATE("Not now"),
			B_TRANSLATE("Use the new offset"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		alert->SetShortcut(0, B_ESCAPE);
		alert->Go(new BInvoker(new BMessage(kMsgOffsetAnswer), BMessenger(this)));
	}

	// a disc being tried in a drive isn't finished while the next step is still to run
	const bool chainContinues = fRecoveryChain && step != CHAIN_END && !canceled && !fRipScripted
		&& !doubtful.empty() && fRetry.empty() && !message->GetBool("recovered", false);
	if (!canceled && !chainContinues) {
		// tracks, not files: what was ripped, what verified, and what is left to look at
		const int32 total = (int32)fRipped.size();
		int32 verifiedTracks = 0;
		for (int32 index : fRipped) {
			if (_TrackVerified(index))
				verifiedTracks++;
		}
		auto plural = [](int32 n, const char* one, const char* many) {
			BString text;
			text.SetToFormat(n == 1 ? one : many, (int)n);
			return text;
		};
		BString drive = fNickname.IsEmpty() ? fDriveModel : fNickname;
		BString text;
		if (!drive.IsEmpty())
			text << drive << ": ";
		notification_type type = B_INFORMATION_NOTIFICATION;
		if (failed > 0) {
			type = B_ERROR_NOTIFICATION;
			text << plural(failed, B_TRANSLATE("%d file didn't save."),
				B_TRANSLATE("%d files didn't save."));
		} else if (total > 0 && verifiedTracks == total) {
			text << plural(total, B_TRANSLATE("the track was ripped and verified."),
				B_TRANSLATE("all %d tracks were ripped and verified."));
		} else if (verifiedTracks > 0) {
			BString counts;
			counts.SetToFormat(B_TRANSLATE("%d of %d tracks verified."), (int)verifiedTracks,
				(int)total);
			text << counts;
		} else {
			text << plural(total, B_TRANSLATE("%d track was ripped. No database could verify "
				"it."), B_TRANSLATE("%d tracks were ripped. No database could verify them."));
		}
		if (failed == 0 && uncertain > 0) {
			type = B_IMPORTANT_NOTIFICATION;
			text << " " << plural(uncertain, B_TRANSLATE("%d track couldn't be confirmed: listen "
				"to it."), B_TRANSLATE("%d tracks couldn't be confirmed: listen to them."));
		}
		if (failed == 0 && !doubtful.empty()) {
			type = B_IMPORTANT_NOTIFICATION;
			text << " " << B_TRANSLATE("Click to see what to try next.");
		}
		BNotification notification(type);
		notification.SetGroup("CD Masher");
		notification.SetMessageID(BString("done ") << fDriveChoice << " " << fDisc.id);
		notification.SetTitle(fAlbum.title);
		notification.SetContent(text);
		notification.SetOnClickApp("application/x-vnd.OJDorson-CDMasher");
		notification.AddOnClickArg("--show-drive");
		notification.AddOnClickArg(fDriveChoice);
		notification.Send();
	}

	// a track that the reads of every drive together matched needs no more drives
	if (fShared.merge.active && message->GetBool("recovered", false) && unmatched.empty()) {
		fShared.merge.active = false;
		fSettings.mergeDisc = "";
		_SaveSettings();
	}
	// another drive may read what this one couldn't, and the reads are combined
	const bool mergeOffer = !canceled && message->GetBool("recovered", false)
		&& !unmatched.empty() && troubled.empty() && !fRipScripted
		&& fShared.driveCount >= 2 && !fDriveChoice.IsEmpty()
		&& message->GetInt32("merge drives", 1) < fShared.driveCount;
	// a disc being tried in a drive goes on by itself, as ChainNextStep says
	if (fRecoveryChain && (canceled || fRipScripted || message->GetBool("recovered", false)
			|| doubtful.empty() || !fRetry.empty() || step == CHAIN_END))
		fRecoveryChain = false;
	if (fRecoveryChain && fRipThread < 0) {
		fStatus->SetFont(be_plain_font);
		if (step == CHAIN_CAREFUL) {
			fChainNote = B_TRANSLATE("Still in doubt: reading again, carefully");
			fChainHead = B_TRANSLATE("The plain read couldn't verify every track.");
			fChainSub = doubtful.size() == 1
				? B_TRANSLATE("Reading it again, carefully: it is read twice and the two reads "
					"are compared.")
				: B_TRANSLATE("Reading them again, carefully: each is read twice and the two "
					"reads are compared.");
			fStatus->SetText(fChainNote);
			fRecoverNext = false;
		} else {
			BString text;
			text.SetToFormat(B_TRANSLATE("%d of %d tracks matched; %d still in doubt: "
				"recovering by rereading"), (int)(fRipped.size()
				- std::min(fRipped.size(), doubtful.size())), (int)fRipped.size(),
				(int)doubtful.size());
			fChainNote = text;
			{
				BString head;
				head.SetToFormat(B_TRANSLATE("The plain read matched %d of %d tracks; %d still in "
					"doubt."), (int)(fRipped.size() - std::min(fRipped.size(), doubtful.size())),
					(int)fRipped.size(), (int)doubtful.size());
				fChainHead = head;
				fChainSub = B_TRANSLATE("Recovering by rereading, and by combining the readings "
					"other drives saved. This can take a while.");
			}
			fStatus->SetText(text);
			fRecoverNext = true;
		}
		fAgain = doubtful;
		PostMessage(kMsgRipAgain);
		return;
	}
	// recovery is offered once, after a careful read; a second go would only repeat it
	const bool recoverOffer = !canceled && message->GetBool("careful", false)
		&& !message->GetBool("recovered", false)
		&& !doubtful.empty() && fRetry.empty() && !fRipScripted
		&& !fDriveModel.IsEmpty();
	// stopping doesn't undo the trouble already met; after a careful read, rereading the same
	// tracks the same way would only repeat it
	const bool offer = !troubled.empty();
	// only when every file passed, so a disc worth retrying stays in the drive
	const bool eject = !retried && succeeded && uncertain == 0 && message->GetInt32("ok", 0) > 0
		&& fEject->Value() == B_CONTROL_ON;
	if (eject && !offer && !recoverOffer && !mergeOffer)
		_EjectAfterRip(summary);

	if (fRipScripted) {
		fRipScripted = false;
		return;
	}
	const bool canRetry = !fRetry.empty();
	// what the strip is chosen from, and what its buttons will do
	std::set<int32> inDoubt = troubled;
	inDoubt.insert(unmatched.begin(), unmatched.end());
	fRipFacts = AdviceFacts();
	fRipFacts.afterRip = true;
	fRipFacts.ripped = (int)fRipped.size();
	fRipFacts.uncertain = (int)uncertain;
	fRipFacts.databasesKnowDisc = fArState == 3 || fCtdbState == 3;
	fRipFacts.databasesAsked = fArState != 0 || fCtdbState != 0;
	fRipFacts.databasesAnswered = fArState == 1 || fArState == 3 || fCtdbState == 1
		|| fCtdbState == 3;
	// with no entries anywhere nothing can verify; otherwise what isn't in doubt did
	fRipFacts.verified = !fRipFacts.databasesKnowDisc ? 0 : std::max(0, fRipFacts.ripped
		- std::max((int)inDoubt.size(), (int)uncertain));
	fRipFacts.failedEncodes = canRetry ? std::max((int)failed, 1) : 0;
	fRipFacts.restOfDiscVerified = fRipFacts.verified > 0 || !fLibraryGood.empty();
	fRipFacts.nothingMatched = fRipFacts.verified == 0 && fRipFacts.ripped > 0
		&& !inDoubt.empty() && !offer && !recoverOffer && !mergeOffer && failed == 0;
	fRipFacts.canRecover = recoverOffer;
	fRipFacts.canRedo = offer && !message->GetBool("careful", false);
	fRipFacts.carefulDone = message->GetBool("careful", false);
	fAsk.merge = false;
	fAsk.recover = recoverOffer;
	fAsk.troubled = recoverOffer ? doubtful : troubled;
	fAsk.canceled = canceled;
	fAsk.canRetry = canRetry && !recoverOffer;
	fAsk.eject = eject;
	fAsk.summary = summary;
	if (_UpdateAdvice(true))
		return;
	BString report(message->GetString("report", ""));
	if (canRetry) {
		report << B_TRANSLATE("The audio was kept, so the disc isn't read again. Fix the "
			"problem, then retry the failed encodes.") << "\n";
	}
	if (report.IsEmpty() && !offer)
		return;
	// which disc, in which drive: with several rips at once the alert must say
	BString text;
	text << fAlbum.artist << " - " << fAlbum.title;
	if (!fNickname.IsEmpty())
		text << "  (" << fNickname << ")";
	text << "\n\n" << summary << "\n\n" << report;
	BString mismatched;
	int32 mismatch;
	for (int32 i = 0; message->FindInt32("ar mismatch", i, &mismatch) == B_OK; i++) {
		if (!mismatched.IsEmpty())
			mismatched << ", ";
		mismatched << mismatch;
		for (const Track& track : fAlbum.tracks) {
			if (track.number == mismatch)
				mismatched << " (" << track.title << ")";
		}
	}
	if (!mismatched.IsEmpty() && report.FindFirst("AccurateRip") < 0) {
		BString line;
		line.SetToFormat(B_TRANSLATE("Not matching AccurateRip: %s."), mismatched.String());
		text << line << "\n";
	}
	if (!offer) {
		// the drive may be on a tab behind the one you are looking at: OK takes you to it
		(new BAlert("report", text, B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go(new BInvoker(new BMessage(kMsgReportAnswered),
			BMessenger(this)));
	}
}


void
DiscPanel::_RipAlertAnswered(int32 choice)
{
	if (choice == 0) {
		if (fAsk.eject)
			_EjectAfterRip(fAsk.summary);
		return;
	}
	if (fAsk.merge) {
		fShared.merge.active = true;
		fShared.merge.discID = fDisc.id;
		fShared.merge.origin = fDriveChoice;
		fShared.merge.drives = fAsk.drives;
		fShared.merge.trackNumbers.clear();
		for (int32 index : fAsk.troubled) {
			if (index >= 0 && index < (int32)fAlbum.tracks.size())
				fShared.merge.trackNumbers.insert(fAlbum.tracks[index].number);
		}
		fSettings.mergeDisc = fShared.merge.discID;
		fSettings.mergeOrigin = fShared.merge.origin;
		fSettings.mergeDrives = fShared.merge.drives;
		fSettings.mergeTracks.assign(fShared.merge.trackNumbers.begin(),
			fShared.merge.trackNumbers.end());
		_SaveSettings();
		// the disc stays until a drive is chosen, so the choice can be made from the list
		_ShowRecordBanner();
		if (_FreeDrives().empty())
			_EjectAfterRip(fAsk.summary);
		else
			_ShowDriveMenu();
		return;
	}
	if (fAsk.recover) {
		fAgain = fAsk.troubled;
		fRecoverNext = true;
		PostMessage(kMsgRipAgain);
		return;
	}
	if (fAsk.canRetry && choice == 1) {
		PostMessage(kMsgRetryEncodes);
		return;
	}
	if (!fAsk.canceled && !fAsk.canRetry && choice == 1)
		fAgain.insert(fRipped.begin(), fRipped.end());
	else
		fAgain = fAsk.troubled;
	PostMessage(kMsgRipAgain);
}


// Live figures while ripping; the total time and the records once it's over.
void
DiscPanel::_ShowStats()
{
	if (fRipStarted == 0) {
		fStats->SetText("");
		fLive->SetText("");
		fLive2->SetText("");
		return;
	}

	bool live = fRipThread >= 0;
	int32 seconds = fRipTime / 1000000;
	BString text;
	text.SetToFormat(live ? B_TRANSLATE("Elapsed: %d:%02d")
		: B_TRANSLATE("Last rip: total time %d:%02d"), (int)(seconds / 60),
		(int)(seconds % 60));
	// figures kept from another disc say which
	if (!live && fLastRipDisc != fDisc.id && !fLastRipAlbum.IsEmpty())
		text.ReplaceFirst("Last rip:", BString("Last rip (") << fLastRipAlbum << "):");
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
	// the live figures have a line of their own while ripping
	if (live) {
		// two lines: how far it has got, then how fast it is going
		BString figures, speeds;
		figures.SetToFormat(B_TRANSLATE("Elapsed %d:%02d"), (int)(seconds / 60),
			(int)(seconds % 60));
		// how much of the track being read is in, in time and in bytes
		if (fReadingIndex >= 0 && fReadingIndex < (int32)fAlbum.tracks.size()
				&& !fReadingDone) {
			const Track& track = fAlbum.tracks[fReadingIndex];
			const int32 total = track.length / 1000000;
			const int32 done = total * fReadPart;
			const double mib = (double)track.frames * 2352 / (1024 * 1024);
			// the pass or stage, when the reading has several
			BString where;
			where.SetToFormat(B_TRANSLATE("Track %d"), (int)track.number);
			if (!fStage.IsEmpty() && fStageTrack == fReadingIndex)
				where << ", " << fStage;
			part.SetToFormat(B_TRANSLATE("%s: %d:%02d of %d:%02d (%.1f of %.1f MiB)"),
				where.String(), (int)(done / 60), (int)(done % 60), (int)(total / 60),
				(int)(total % 60), mib * fReadPart, mib);
			figures << " · " << part;
		}
		if (read > 0) {
			speeds.SetToFormat(B_TRANSLATE("Reading %.1f× (%.1f MiB/s)"), read / (44100 * 4),
				read / (1024 * 1024));
		} else
			speeds = B_TRANSLATE("Reading: waiting for the drive");
		double encode = fLatestEncode > 0 ? fLatestEncode : 0;
		if (encode > 0) {
			part.SetToFormat(B_TRANSLATE("Encoding %.0f× (%s)"), encode,
				FormatName((Format)fLatestFormat));
			speeds << " · " << part;
		}
		part.SetToFormat(B_TRANSLATE("%d encoding"), (int)fActiveEncoders);
		speeds << " · " << part;
		fLive->SetText(figures);
		fLive2->SetText(speeds);
		fLive->SetToolTip(text.String());
		fLive2->SetToolTip(text.String());
	} else {
		fLive->SetText("");
		fLive2->SetText("");
		fLive->SetToolTip((const char*)NULL);
		fLive2->SetToolTip((const char*)NULL);
	}
}


void
DiscPanel::_EjectAfterRip(const BString& outcome)
{
	// the line stays until the next disc, so it says which disc it is about
	BString rest(outcome);
	if (rest.Length() > 0 && rest[0] >= 'A' && rest[0] <= 'Z') {
		BString first(rest.String(), 1);
		rest.Remove(0, 1);
		rest.Prepend(first.ToLower());
	}
	fEjectedOutcome.SetToFormat("%s: %s; ", fAlbum.artist.String(), fAlbum.title.String());
	fEjectedOutcome << rest;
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
DiscPanel::_AnimateRip(const BMessage* message)
{
	if (fRipThread < 0 || fReadShare.size() != fAlbum.tracks.size())
		return;
	const int32 reading = message->GetInt32("reading index", -1);
	const bool allRead = message->GetBool("reading done", false);
	bool checking = false;
	// a track read again starts from the beginning without the totals growing
	const float rawPart = message->GetFloat("read part", 0);
	const bool moving = reading >= 0 && rawPart != fAnimPart;
	fAnimPart = rawPart;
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
		fStage != B_TRANSLATE_CONTEXT("Checking position", "Ripper"), moving);
}


void
DiscPanel::_AnimateEnd(const BMessage* message, bool canceled)
{
	if (canceled) {
		fAnimation->Reset();
		return;
	}

	// the folder of the best files this rip made or found there: the lossless format's if any,
	// else the lossy one's; whatever came of the rip, it is one click away
	std::vector<BString> paths;
	for (const char* kind : { "saved", "kept" }) {
		BString format(kind);
		format << " format";
		for (bool lossy : { false, true }) {
			BString path;
			for (int32 i = 0; message->FindString(kind, i, &path) == B_OK; i++) {
				if (IsLossy((Format)message->GetInt32(format.String(), i, 0)) == lossy)
					paths.push_back(path);
			}
			if (!paths.empty())
				break;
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
		fAnimation->Fail(places, folder, names);
		return;
	}

	if (names.empty())
		fAnimation->Reset();
	else {
		fAnimation->SetMismatch(message->HasInt32("ar mismatch"));
		fAnimation->Finish(folder, names);
	}
}


// Saved Tracker queries about how the music was ripped. Each only finds files on
// volumes that have the index, and only files ripped by a version that writes it.
void
DiscPanel::BuildQueriesMenu(BMenuBar* menuBar)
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
	add(queries, B_TRANSLATE("Didn't match AccurateRip"), "Rip:AccurateRip==\"Mismatch\" || Rip:AccurateRip==\"No match\" || Rip:AccurateRip==\"Suspect\"");
	add(queries, B_TRANSLATE("Didn't match CTDB"), "Rip:CTDB==\"Mismatch\" || Rip:CTDB==\"No match\" || Rip:CTDB==\"Suspect\"");
	add(queries, B_TRANSLATE("Suspect tracks"), "Rip:AccurateRip==\"Suspect\" || Rip:CTDB==\"Suspect\"");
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
DiscPanel::_MusicFolders() const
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
DiscPanel::_ForgetDone()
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
DiscPanel::_StartUpdateCheck(bool manual)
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
DiscPanel::_UpdateChecked(BMessage* message)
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
DiscPanel::_SaveSettings()
{
	// only the chosen format in each group is ever on
	for (FormatSettings& format : fSettings.formats)
		format.enabled = false;
	for (int32 row = 0; row < kRows; row++)
		fSettings.formats[_RowFormat(row)].enabled = fEnabled[row]->Value() == B_CONTROL_ON;
	fSettings.formats[FORMAT_IMAGE].enabled = fImage->Value() == B_CONTROL_ON;
	fSettings.formats[FORMAT_WAV].enabled = fWav->Value() == B_CONTROL_ON;
	BMenuItem* marked = fQuality->Menu()->FindMarked();
	if (marked != NULL)
		fSettings.quality[fSettings.lossyFormat] = fQuality->Menu()->IndexOf(marked);
	if (!fDriveModel.IsEmpty())
		fSettings.SetEject(fDriveModel, fEject->Value() == B_CONTROL_ON);
	if (fShared.driveCount <= 1)
		fSettings.ripWhenInserted = fAutoRip->Value() == B_CONTROL_ON;
	_SendPreferences();
	fSettings.columns.MakeEmpty();
	fTracks->SaveState(&fSettings.columns);
	fSettings.Save();
}


enum {
	kMsgDrivesFound = 'drFd',
	kMsgContinueSync = 'cnSy',
	kMsgRefreshTabs = 'rfTb',
	kMsgTabSelected = 'tbSl',
	kMsgCloseTrays = 'clTr',
	kMsgOpenTrays = 'opTr',
	kMsgToggleAutoRip = 'tgAr',
	kMsgToggleEject = 'tgEj'
};


// Asking each drive who it is can take seconds, so it never happens on the window's thread.
// It also looks at each tray, and once per drive per run finds out whether it can pull its tray
// in: the load command is harmless to a drive that has a disc in, and a laptop drive refuses.
static int32
DriveListThread(void* data)
{
	static std::set<BString> sProbed;
	static std::set<BString> sRefuses;	// drives that can't pull their own tray in
	static std::mutex sProbedLock;
	BMessenger* target = static_cast<BMessenger*>(data);
	BMessage message(kMsgDrivesFound);
	const std::vector<DriveInfo> drives = FindOpticalDrives();
	// each drive is looked at on its own thread: one after another, the trays took seconds
	struct Look {
		TrayCondition	tray = TRAY_HAS_DISC;
		bool			refuses = false;
		bool			looked = false;
	};
	std::vector<Look> looks(drives.size());
	std::vector<std::thread> workers;
	for (size_t i = 0; i < drives.size(); i++) {
		workers.emplace_back([&, i]() {
			const DriveInfo& drive = drives[i];
			if (DriveClaimed(drive.device))
				return;
			looks[i].tray = DriveTray(drive.device.String());
			looks[i].looked = true;
			bool first = false;
			if (looks[i].tray == TRAY_HAS_DISC) {
				std::lock_guard<std::mutex> lock(sProbedLock);
				first = sProbed.insert(drive.Name()).second;
			}
			if (first && LoadTray(drive.device.String()) == B_NOT_SUPPORTED) {
				looks[i].refuses = true;
				std::lock_guard<std::mutex> lock(sProbedLock);
				sRefuses.insert(drive.device);
			}
		});
	}
	for (std::thread& worker : workers)
		worker.join();
	// a disc in a drive that Haiku hasn't mounted is never one that was unmounted on purpose, as
	// unmounting ejects it: ask Haiku to look, a few times while the disc spins up
	static std::map<BString, int> sMountTries;
	static std::set<BString> sHealed;		// drives whose disc has had its tray moved
	std::set<BString> mounted;
	for (const auto& disc : MountedDiscs())
		mounted.insert(disc.first);
	bool retry = false;
	for (size_t i = 0; i < drives.size(); i++) {
		int& tries = sMountTries[drives[i].device];
		if (!looks[i].looked)
			continue;
		if (looks[i].tray != TRAY_HAS_DISC || mounted.count(drives[i].device) > 0) {
			tries = 0;
			sHealed.erase(drives[i].device);
		} else if (tries < 6) {
			tries++;
			MountAudioCD();
			retry = true;
		} else if (sHealed.insert(drives[i].device).second) {
			// asking again has found nothing: once for this disc, move the tray (on a thread of
			// its own, as it takes a while), but only when this drive is known to close it
			bool canClose;
			{
				std::lock_guard<std::mutex> lock(sProbedLock);
				canClose = sProbed.count(drives[i].Name()) > 0
					&& sRefuses.count(drives[i].device) == 0;
			}
			if (canClose) {
				struct Heal { BString device; BMessenger target; };
				Heal* heal = new Heal{ drives[i].device, *target };
				std::thread([heal]() {
					HealUnmountedDisc(heal->device, true);
					heal->target.SendMessage(kMsgSyncPanels);
					delete heal;
				}).detach();
			}
		}
	}
	if (retry)
		message.AddBool("retry", true);
	for (size_t i = 0; i < drives.size(); i++) {
		message.AddString("device", drives[i].device);
		message.AddString("name", drives[i].Name());
		if (looks[i].refuses)
			message.AddString("refuses", drives[i].Name());
		message.AddInt32("tray", looks[i].tray);
	}
	target->SendMessage(&message);
	delete target;
	return 0;
}


struct TrayJob {
	std::vector<BString>	devices;
	std::vector<BString>	names;
	BMessenger				target;
};


// Closes the tray of each given drive. One that refuses is reported, so it's left for a hand to
// push and never asked again.
static int32
CloseTraysThread(void* data)
{
	TrayJob* job = static_cast<TrayJob*>(data);
	std::vector<BString> closed;
	for (size_t i = 0; i < job->devices.size(); i++) {
		status_t status = LoadTray(job->devices[i].String());
		if (status == B_OK)
			closed.push_back(job->devices[i]);
		else if (status == B_NOT_SUPPORTED) {
			BMessage refused(kMsgTrayRefused);
			refused.AddString("name", job->names[i]);
			job->target.SendMessage(&refused);
		}
	}
	// a disc takes a while to spin up; once it is ready Haiku is asked to mount it
	for (int tries = 0; tries < 20 && !closed.empty(); tries++) {
		snooze(2000000);
		bool waiting = false;
		for (const BString& device : closed)
			waiting = waiting || !DriveHasMedia(device.String());
		if (!waiting)
			break;
	}
	MountAudioCD();
	job->target.SendMessage(kMsgSyncPanels);
	delete job;
	return 0;
}


// the tab strip, telling the window when another tab comes to the front
class DriveTabView : public BTabView {
public:
	DriveTabView(BMessenger target)
		:
		BTabView("drives", B_WIDTH_FROM_LABEL),
		fTarget(target)
	{
	}

	// a tab is its label and this much; tabs fill the strip, the spare room shared equally
	static float Padding()
	{
		return ceilf(be_control_look->DefaultLabelSpacing() * 3.3f);
	}

	static float Offset()
	{
		return BControlLook::ComposeSpacing(B_USE_WINDOW_SPACING);
	}

	float StripWidth() const
	{
		return Bounds().Width() - 2 * Offset();
	}

	virtual BRect TabFrame(int32 index) const
	{
		BRect frame = BTabView::TabFrame(index);
		const int32 count = CountTabs();
		if (count == 0 || !frame.IsValid())
			return frame;
		float total = 0;
		for (int32 i = 0; i < count; i++)
			total += StringWidth(TabAt(i)->Label()) + Padding();
		const float extra = std::max(0.0f, (StripWidth() - total) / count);
		float left = Offset();
		for (int32 i = 0; i < index; i++)
			left += StringWidth(TabAt(i)->Label()) + Padding() + extra;
		frame.left = left;
		frame.right = left + StringWidth(TabAt(index)->Label()) + Padding() + extra;
		return frame;
	}

	virtual void Select(int32 tab)
	{
		BTabView::Select(tab);
		fTarget.SendMessage(kMsgTabSelected);
	}

	// each tab says which drive it is
	void SetTip(int32 tab, const char* text)
	{
		if ((int32)fTips.size() <= tab)
			fTips.resize(tab + 1);
		fTips[tab] = text;
	}

	virtual bool GetToolTipAt(BPoint where, BToolTip** tip)
	{
		// a child view's pointer is asked about too, in its own coordinates: only the strip
		// itself, under the pointer, has tabs to describe
		uint32 buttons;
		GetMouse(&where, &buttons, false);
		if (!Bounds().Contains(where) || where.y > TabFrame(0).bottom + 2)
			return false;
		for (int32 i = 0; i < CountTabs() && i < (int32)fTips.size(); i++) {
			if (!TabFrame(i).Contains(where) || fTips[i].IsEmpty())
				continue;
			if (fTip == NULL)
				fTip = new BTextToolTip("");
			fTip->SetText(fTips[i].String());
			*tip = fTip;
			return true;
		}
		return false;
	}

	~DriveTabView()
	{
		if (fTip != NULL)
			fTip->ReleaseReference();
	}

	void ShowStrip(bool show)
	{
		// the strip is the first thing in the view; hiding it leaves just the panel
		BView* strip = ChildAt(0);
		if (strip == NULL || strip == ContainerView())
			return;
		if (show && strip->IsHidden(strip))
			strip->Show();
		else if (!show && !strip->IsHidden(strip))
			strip->Hide();
	}

private:
	BMessenger			fTarget;
	std::vector<BString>	fTips;
	BTextToolTip*		fTip = NULL;
};


static void StartupLog(const char* what);


MainWindow::MainWindow()
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE_SYSTEM_NAME("CD Masher"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE),
	fTabView(NULL)
{
	fSettings.Load();
	PruneRipLogs();
	SetDiscogsToken(fSettings.discogsToken);
	fShared.window = BMessenger(this);
	// a combining of drives' readings that was under way when CD Masher last quit goes on
	if (!fSettings.mergeDisc.IsEmpty() && !fSettings.mergeTracks.empty()) {
		fShared.merge.active = true;
		fShared.merge.discID = fSettings.mergeDisc;
		fShared.merge.origin = fSettings.mergeOrigin;
		fShared.merge.drives = fSettings.mergeDrives;
		fShared.merge.trackNumbers.insert(fSettings.mergeTracks.begin(),
			fSettings.mergeTracks.end());
	}

	fTabView = new DriveTabView(BMessenger(this));
	// the first panel serves whichever drive has a disc until there is a reason to tell them apart
	DiscPanel* first = new DiscPanel(fSettings, fShared, "", false);
	fPanels.push_back(first);
	_AddTab(first);
	BMenuBar* menuBar = _BuildMenus();
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(menuBar)
		.Add(fTabView);
	fTabView->ShowStrip(false);
	first->Selected(true);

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
	BMessage refresh(kMsgRefreshTabs);
	fClock = new BMessageRunner(BMessenger(this), &refresh, 1000000);
	StartupLog("window built");
	PostMessage(kMsgSyncPanels);
	// well after everything is up: look again at tracks that never verified, and tidy
	// what earlier runs left behind, while nothing of this one can be using it
	{
		std::vector<BString>* folders = new std::vector<BString>();
		for (int i = 0; i < FORMAT_COUNT; i++) {
			if (!fSettings.formats[i].folder.IsEmpty())
				folders->push_back(fSettings.formats[i].folder);
		}
		resume_thread(spawn_thread(CleanupThread, "clean up", B_LOW_PRIORITY, folders));
	}
	BMessage startup(kMsgStartupChecks);
	fStartupChecks = new BMessageRunner(BMessenger(this), &startup, 30000000, 1);
}


MainWindow::~MainWindow()
{
	delete fClock;
}


BMenuBar*
MainWindow::_BuildMenus()
{
	BMenuBar* menuBar = new BMenuBar("menu");
	BLayoutBuilder::Menu<>(menuBar)
		.AddMenu(B_TRANSLATE("App"))
			.AddItem(B_TRANSLATE("About CD Masher"), B_ABOUT_REQUESTED)
			.AddItem(B_TRANSLATE("User Guide"), kMsgUserGuide, 'H')
			.AddItem(B_TRANSLATE("Check for updates" B_UTF8_ELLIPSIS), kMsgUpdateNow)
			.AddItem(B_TRANSLATE("Preferences" B_UTF8_ELLIPSIS), kMsgPreferences, ',')
			.AddItem(B_TRANSLATE("Setup assistant" B_UTF8_ELLIPSIS), kMsgSetup)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Quit"), B_QUIT_REQUESTED, 'Q')
		.End()
		.AddMenu(B_TRANSLATE("Disc"))
			.AddItem(B_TRANSLATE("Look up Album again"), kMsgLookUpAgain, 'R')
			.AddItem(B_TRANSLATE("Select all tracks"), kMsgSelectAllTracks)
			.AddItem(B_TRANSLATE("Eject disc"), kMsgEjectDisc, 'E')
			.AddSeparator()
			.AddItem(B_TRANSLATE("Rip when inserted"), kMsgToggleAutoRip)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Retry failed encodes"), kMsgRetryEncodes)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Forget saved details for this disc"), kMsgForgetSaved)
		.End();

	BLayoutBuilder::Menu<>(menuBar)
		.AddMenu(B_TRANSLATE("Library"))
			.AddItem(B_TRANSLATE("Indexes and attributes" B_UTF8_ELLIPSIS), kMsgLibrary)
			.AddItem(B_TRANSLATE("Tracks that didn't verify" B_UTF8_ELLIPSIS), kMsgShowUnverified)
			.AddItem(B_TRANSLATE("Look again at unverified tracks"), kMsgRecheckNow)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Apply music column layout" B_UTF8_ELLIPSIS),
				kMsgApplyLayout)
			.AddSeparator()
			.AddItem(B_TRANSLATE("Open Pantry"), kMsgOpenPantry)
			.AddItem(B_TRANSLATE("Open Dumbwaiter"), kMsgOpenDumbwaiter)
		.End();

	BLayoutBuilder::Menu<>(menuBar)
		.AddMenu(B_TRANSLATE("Drives"))
		.End()
		.AddMenu(B_TRANSLATE("Window"))
			.AddItem(B_TRANSLATE("Rip monitor"), kMsgShowMonitor, 'M')
			.AddSeparator()
			.AddItem(B_TRANSLATE("Show in Deskbar"), kMsgDeskbar)
			.AddItem(B_TRANSLATE("Desktop drive replicants" B_UTF8_ELLIPSIS), kMsgDriveWidgets)
		.End();

	fPanels[0]->BuildQueriesMenu(menuBar);

	return menuBar;
}


void
MainWindow::Show()
{
	BWindow::Show();
	fPanels[0]->WindowShown();
}


DiscPanel*
MainWindow::_Current() const
{
	int32 tab = fTabView->Selection();
	if (tab >= 0 && tab < (int32)fPanels.size())
		return fPanels[tab];
	return fPanels[0];
}


// What this drive's tab has to say, for the rip monitor.
MonitorRow
DiscPanel::Snapshot() const
{
	MonitorRow row;
	row.device = fDriveChoice;
	int32 packed;
	if (fSettings.monitorColors.FindInt32(fDriveChoice.String(), &packed) == B_OK) {
		row.hasColor = true;
		row.color = make_color((packed >> 16) & 255, (packed >> 8) & 255, packed & 255);
	}
	row.name = fNickname.IsEmpty() ? fDriveModel : fNickname;
	row.album = fAlbum.title;
	row.summary = fLastSummary;
	const bool ripping = fRipThread >= 0;
	row.progress = fProgress->CurrentValue();
	row.elapsed = ripping ? system_time() - fRipStarted : fRipTime;
	row.readX = ripping ? fReadingNow / (44100 * 4) : 0;
	row.encodeX = ripping ? fLatestEncode : 0;
	row.encoders = ripping ? fActiveEncoders : 0;
	int finished = 0, total = 0;
	// the status line says "... finished N of M"
	const char* at = strstr(fLastSummary.String(), "finished ");
	if (ripping && at != NULL)
		sscanf(at, "finished %d of %d", &finished, &total);
	row.finished = finished;
	row.total = total;
	if (ripping)
		row.state = fStalled ? MONITOR_STALLED
			: fRipRecovering ? MONITOR_RECOVERING : MONITOR_RIPPING;
	else if (fQueuedRip)
		row.state = MONITOR_QUEUED;
	else if (fRipStarted != 0 && !fAlbum.tracks.empty() && !fLastRip.IsEmpty()
			&& fLastRipDisc == fDisc.id && fOutcomeCurrent) {
		row.state = fLastRip.StartsWith("done") ? MONITOR_DONE
			: fLastRip.StartsWith("stopped") ? MONITOR_STOPPED : MONITOR_PROBLEMS;
		row.total = fRipped.size();
		row.finished = fRipped.size();
	} else if (fAlbum.tracks.empty())
		row.state = fTray == TRAY_OPENED ? MONITOR_TRAY_OPEN : MONITOR_NO_DISC;
	else
		row.state = MONITOR_READY;
	return row;
}


// Preference changes reach every disc; the rest are for the tab in front.
static bool
ForEveryPanel(uint32 what)
{
	switch (what) {
		case kMsgPrefsSet:
		case kMsgPrefsClear:
		case kMsgPrefsAlbumLog:
		case kMsgPrefsAccurateRip:
		case kMsgPrefsCTDB:
		case kMsgPrefsCTDBRepair:
		case kMsgPrefsRecheck:
		case kMsgPrefsExtraTags:
		case kMsgPrefsBothNames:
		case kMsgPrefsLookup:
		case kMsgPrefsUpdate:
		case kMsgPrefsNames:
		case kMsgDriveOffset:
		case kMsgDriveOptions:
		case kMsgDriveSpeed:
			return true;
	}
	return false;
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case B_QUIT_REQUESTED:
			BWindow::MessageReceived(message);
			break;

		case B_GET_PROPERTY:
		case B_SET_PROPERTY:
		case B_EXECUTE_PROPERTY:
			if (!_Current()->_HandleScript(message))
				BWindow::MessageReceived(message);
			break;

		case B_NODE_MONITOR:
		{
			int32 opcode = message->GetInt32("opcode", 0);
			if ((opcode == B_DEVICE_MOUNTED || opcode == B_DEVICE_UNMOUNTED) && !fSyncPending) {
				fSyncPending = true;
				fLastEvent = system_time();
				// a tray may still be moving, and a drive asked at that moment can stall
				BMessage sync(kMsgSyncPanels);
				BMessageRunner::StartSending(BMessenger(this), &sync, 8000000, 1);
			}
			break;
		}

		case kMsgSyncPanels:
			fSyncPending = false;
			if (!fDriveListBusy) {
				fDriveListBusy = true;
				BMessenger* target = new BMessenger(this);
				resume_thread(spawn_thread(DriveListThread, "list drives", B_NORMAL_PRIORITY,
					target));
			}
			break;

		case kMsgDrivesFound:
		{
			StartupLog("drive list arrived");
			fDrives.clear();
			BString device, name;
			for (int32 i = 0; message->FindString("device", i, &device) == B_OK
					&& message->FindString("name", i, &name) == B_OK; i++) {
				DriveEntry entry;
				entry.device = device;
				entry.name = name;
				entry.tray = (TrayCondition)message->GetInt32("tray", TRAY_UNKNOWN);
				// the thread asked this drive's tray condition in the order it listed them
				int32 tray;
				if (message->FindInt32("tray", i, &tray) == B_OK)
					entry.tray = (TrayCondition)tray;
				fDrives.push_back(entry);
			}
			BString refuses;
			bool learned = false;
			for (int32 i = 0; message->FindString("refuses", i, &refuses) == B_OK; i++) {
				fSettings.SetCanCloseTray(refuses, false);
				learned = true;
			}
			if (learned)
				fSettings.Save();
			fDriveListBusy = false;
			_SyncPanels();
			if (message->GetBool("retry", false) && !fSyncPending) {
				fSyncPending = true;
				BMessage again(kMsgSyncPanels);
				BMessageRunner::StartSending(BMessenger(this), &again, 4000000, 1);
			}
			break;
		}

		case kMsgShowMonitor:
			_ShowMonitor();
			break;

		case kMsgDriveWidgets:
			_ShowDriveWidgets();
			break;

		case kMsgTrayAction:
		{
			const BString action = message->GetString("action", "");
			if (action == "monitor")
				_ShowMonitor();
			else if (action == "rip" || action == "eject") {
				// every drive that has a disc and isn't busy
				for (DiscPanel* panel : fPanels) {
					if (panel->HasDisc() && !panel->Busy())
						PostMessage(action == "rip" ? kMsgRip : kMsgEjectDisc, panel);
				}
			}
			break;
		}

		case kMsgMonitorSetColor:
		{
			const BString device = message->GetString("device", "");
			int32 packed;
			fSettings.monitorColors.RemoveName(device.String());
			if (!device.IsEmpty() && message->FindInt32("color", &packed) == B_OK)
				fSettings.monitorColors.AddInt32(device.String(), packed);
			fSettings.Save();
			_UpdateMonitor();
			break;
		}

		case kMsgMonitorPick:
		{
			BString device = message->GetString("device", "");
			for (size_t i = 0; i < fPanels.size(); i++) {
				if (fPanels[i]->Drive() == device)
					fTabView->Select(i);
			}
			Activate();
			break;
		}

		case kMsgRefreshTabs:
			_UpdateTabs();
			_UpdateMonitor();
			// every so often the trays are looked at again, as a hand on a drive's button or a
			// disc put in leaves no trace of its own; never just after something moved
			if (++fTicks % 12 == 0 && !fDriveListBusy && !fSyncPending
					&& system_time() - fLastEvent > 20000000) {
				fDriveListBusy = true;
				BMessenger* target = new BMessenger(this);
				resume_thread(spawn_thread(DriveListThread, "list drives", B_NORMAL_PRIORITY,
					target));
			}
			break;

		case kMsgContinueSync:
			_SyncPanels();
			break;

		case kMsgBusFree:
			for (DiscPanel* panel : fPanels)
				panel->StartQueuedRip();
			break;

		case kMsgCloseTrays:
		{
			TrayJob* job = new TrayJob();
			job->target = BMessenger(this);
			for (const DriveEntry& drive : fDrives) {
				if (drive.tray == TRAY_OPENED && fSettings.CanCloseTray(drive.name)) {
					job->devices.push_back(drive.device);
					job->names.push_back(drive.name);
				}
			}
			resume_thread(spawn_thread(CloseTraysThread, "close trays", B_NORMAL_PRIORITY,
				job));
			break;
		}

		case kMsgDrivesReport:
		{
			DriveReportRequest* request = new DriveReportRequest{ BMessenger(this), "", {} };
			for (DiscPanel* panel : fPanels) {
				const BString name = panel->DriveModel();
				DriveReportEntry entry;
				entry.device = panel->Drive();
				int32 offset = 0;
				if (fSettings.driveOffsets.FindInt32(name.String(), &offset) == B_OK)
					entry.offset.SetToFormat("%+d", (int)offset);
				entry.source = fSettings.offsetSources.GetString(name.String(), "");
				const int32 speed = fSettings.SpeedFor(name);
				if (speed > 0)
					entry.speed.SetToFormat("%d\xC3\x97", (int)speed);
				else
					entry.speed = "the drive's own default";
				entry.calibration = fSettings.driveCalibration.GetString(name.String(), "");
				entry.calibration.ReplaceAll("\n", " ");
				entry.warmUp = fSettings.WarmUpFor(name);
				request->entries.push_back(entry);
				if (request->title.IsEmpty())
					request->title = name;
			}
			if (fPanels.size() > 1)
				request->title.SetToFormat("%d drives", (int)fPanels.size());
			StartThread(DriveReportThread, "drive report", request);
			break;
		}

		case kMsgShowDriveReport:
			(new DriveReportWindow(message->GetString("title", ""),
				message->GetString("report", "")))->Show();
			break;

		case kMsgOpenTrays:
			// only drives that nothing is using
			for (DiscPanel* panel : fPanels) {
				if (!panel->Busy() && !panel->Drive().IsEmpty())
					panel->Eject();
			}
			break;

		case kMsgTrayRefused:
			fSettings.SetCanCloseTray(message->GetString("name", ""), false);
			fSettings.Save();
			break;

		case kMsgToggleAutoRip:
			_Current()->ToggleAutoRip();
			break;

		case kMsgShowUnverified:
			if (fUnverified == NULL)
				fUnverified = new UnverifiedWindow(BMessenger(this));
			else
				fUnverified->Refresh();
			if (fUnverified->IsHidden())
				fUnverified->Show();
			fUnverified->Activate();
			break;

		case kMsgRecheckNow:
			fRecheckForced = true;
			StartRecheck(BMessenger(this), true, fSettings.checkAccurateRip,
				fSettings.checkCTDB);
			break;

		case kMsgStartupChecks:
		{
			if (fSettings.recheckUnverified)
				StartRecheck(BMessenger(this), false, fSettings.checkAccurateRip,
					fSettings.checkCTDB);
			fOldRecords = RecordsToConsiderRemoving();
			if (!fOldRecords.empty()) {
				int64 bytes = 0;
				for (const TrackRecord& record : fOldRecords)
					bytes += RecordBytes(record);
				BString text;
				text.SetToFormat(B_TRANSLATE("The saved details of tracks that didn't verify are "
					"over their size limit. To get back under it, the oldest %d (%.1f MB) can "
					"be deleted. They are what lets another drive pick up a doubtful track "
					"where this one left off. Your ripped files are not touched."),
					(int)fOldRecords.size(), bytes / (1024.0 * 1024.0));
				// Keep is the last button, so it is the default
				BAlert* alert = new BAlert("old records", text, B_TRANSLATE("Delete them"),
					B_TRANSLATE("Keep"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
				alert->SetShortcut(1, B_ESCAPE);
				alert->Go(new BInvoker(new BMessage(kMsgRetentionAnswer), BMessenger(this)));
			}
			break;
		}

		case kMsgRetentionAnswer:
		{
			const bool remove = message->GetInt32("which", 1) == 0;
			for (TrackRecord& record : fOldRecords) {
				if (remove)
					RemoveRecord(record.discID, record.trackNumber);
				else {
					// kept: moved to the newest, so the next ask is about others
					record.updated = time(NULL);
					SaveRecord(record);
				}
			}
			fOldRecords.clear();
			if (fUnverified != NULL)
				fUnverified->Refresh();
			break;
		}

		case kMsgRecheckVerified:
		{
			BString text;
			text.SetToFormat(B_TRANSLATE("%s now verifies (%s, confidence %d)."),
				message->GetString("title", ""), message->GetString("by", ""),
				(int)message->GetInt32("confidence", 0));
			BNotification notification(B_INFORMATION_NOTIFICATION);
			notification.SetGroup("CD Masher");
			notification.SetTitle(message->GetString("album", ""));
			notification.SetContent(text);
			notification.Send();
			break;
		}

		case kMsgRecheckEnded:
			if (fRecheckForced) {
				fRecheckForced = false;
				const int32 looked = message->GetInt32("looked", 0);
				const int32 now = message->GetInt32("verified", 0);
				BString text, first, second;
				first.SetToFormat(looked == 1 ? B_TRANSLATE("Looked again at %d track.")
					: B_TRANSLATE("Looked again at %d tracks."), (int)looked);
				second.SetToFormat(now == 1 ? B_TRANSLATE("%d verifies now.")
					: B_TRANSLATE("%d verify now."), (int)now);
				text << first << " " << second;
				BNotification notification(B_INFORMATION_NOTIFICATION);
				notification.SetGroup("CD Masher");
				notification.SetTitle(B_TRANSLATE("Tracks that didn't verify"));
				notification.SetContent(text);
				notification.Send();
			}
			if (fUnverified != NULL)
				fUnverified->Refresh();
			break;

		case kMsgSelectAllTracks:
			_Current()->SelectAllTracks();
			break;

		case kMsgToggleEject:
			_Current()->ToggleEject();
			break;

		case kMsgGoToDrive:
		{
			const int32 index = message->GetInt32("index", -1);
			if (index >= 0 && index < (int32)fPanels.size())
				fTabView->Select(index);
			break;
		}

		case kMsgTabSelected:
		{
			DiscPanel* current = _Current();
			for (DiscPanel* panel : fPanels)
				panel->Selected(panel == current);
			PostMessage(kMsgSyncPanels);
			break;
		}

		default:
			// what a panel doesn't handle climbs back up to the window: don't send it down again
			if (fForwarding) {
				BWindow::MessageReceived(message);
				break;
			}
			fForwarding = true;
			if (ForEveryPanel(message->what)) {
				for (DiscPanel* panel : fPanels)
					panel->MessageReceived(message);
			} else
				_Current()->MessageReceived(message);
			fForwarding = false;
	}
}


static int32
CleanupThread(void* data)
{
	std::vector<BString>* folders = static_cast<std::vector<BString>*>(data);
	CleanUpStorage(*folders);
	delete folders;
	return 0;
}


// Where the time goes when the tabs appear: one line per step, rewritten at each launch.
static void
StartupLog(const char* what)
{
	static bigtime_t start = system_time();
	static bool first = true;
	// the first minutes of a launch are what it is for; the later syncs only grow the file
	static int lines = 0;
	if (++lines > 120)
		return;
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return;
	path.Append("CDMasher/startup-log.txt");
	FILE* file = fopen(path.Path(), first ? "w" : "a");
	first = false;
	if (file == NULL)
		return;
	fprintf(file, "%6lld ms  %s\n", (long long)((system_time() - start) / 1000), what);
	fclose(file);
}


// The longest device paths compare by their numbers, so scsi/1/3 comes before scsi/10/0.
static bool
DeviceBefore(const BString& a, const BString& b)
{
	if (a.IsEmpty() || b.IsEmpty())
		return !a.IsEmpty() && b.IsEmpty();
	const char* x = a.String();
	const char* y = b.String();
	while (*x != '\0' && *y != '\0') {
		if (isdigit(*x) && isdigit(*y)) {
			long m = strtol(x, (char**)&x, 10);
			long n = strtol(y, (char**)&y, 10);
			if (m != n)
				return m < n;
		} else {
			if (*x != *y)
				return *x < *y;
			x++;
			y++;
		}
	}
	return *x == '\0' && *y != '\0';
}


// the model, or the name the user gave the drive
BString
MainWindow::_DriveLabel(const BString& device) const
{
	for (const DriveEntry& drive : fDrives) {
		if (drive.device != device)
			continue;
		BString named = fSettings.driveNames.GetString(drive.name.String(), "");
		if (!named.IsEmpty())
			return named;
		int32 space = drive.name.FindLast(' ');
		BString model;
		drive.name.CopyInto(model, space + 1, drive.name.Length());
		return model;
	}
	return "";
}


void
MainWindow::_ShowDriveWidgets()
{
	std::vector<MonitorRow> rows;
	for (DiscPanel* panel : fPanels)
		rows.push_back(panel->Snapshot());
	if (fDriveWidgets == NULL)
		fDriveWidgets = new DriveWidgetsWindow(BMessenger(this), rows);
	fDriveWidgets->SetRows(rows);
	if (fDriveWidgets->IsHidden())
		fDriveWidgets->Show();
	fDriveWidgets->Activate();
}


void
MainWindow::_ShowMonitor()
{
	if (fMonitor == NULL)
		fMonitor = new RipMonitor(BMessenger(this));
	_UpdateMonitor();
	if (fMonitor->IsHidden())
		fMonitor->Show();
	fMonitor->Activate();
}


// Once a second: fresh rows for the monitor window and its widgets.
void
MainWindow::_UpdateMonitor()
{
	const bool window = fMonitor != NULL && !fMonitor->IsHidden();
	const bool drives = fDriveWidgets != NULL && !fDriveWidgets->IsHidden();
	const bool widgets = MonitorWidgetsExist();
	if (!window && !drives && !widgets)
		return;
	std::vector<MonitorRow> rows;
	for (DiscPanel* panel : fPanels)
		rows.push_back(panel->Snapshot());
	if (window)
		fMonitor->SetRows(rows);
	if (drives)
		fDriveWidgets->SetRows(rows);
	if (widgets)
		MonitorWidgetPush(rows);
}


DiscPanel*
MainWindow::_AddPanel(const BString& device, bool settle)
{
	StartupLog(BString("panel starts: ") << device);
	DiscPanel* panel = new DiscPanel(fSettings, fShared, device, settle);
	StartupLog("  built");
	fPanels.push_back(panel);
	_AddTab(panel);
	StartupLog("  in its tab");
	return panel;
}


// A tab owns the view it holds and deletes it, so each holds a box, and the panel can be taken
// out of it first.
void
MainWindow::_AddTab(DiscPanel* panel)
{
	BGroupView* box = new BGroupView(B_VERTICAL, 0);
	box->AddChild(panel);
	fTabView->AddTab(box);
}


void
MainWindow::_RemoveTab(int32 index, DiscPanel* panel)
{
	BTab* tab = fTabView->RemoveTab(index);
	panel->RemoveSelf();
	delete tab;
}


void
MainWindow::_RemovePanel(DiscPanel* panel)
{
	for (size_t i = 0; i < fPanels.size(); i++) {
		if (fPanels[i] != panel)
			continue;
		_RemoveTab(i, panel);
		fPanels.erase(fPanels.begin() + i);
		delete panel;
		return;
	}
}


// Every drive gets a tab, with a disc in it or not, in the order Haiku found the drives. A tab
// goes only when its drive has been gone for two looks, and is not busy.
void
MainWindow::_SyncPanels()
{
	StartupLog("sync starts");
	std::sort(fDrives.begin(), fDrives.end(), [](const DriveEntry& a, const DriveEntry& b) {
		return DeviceBefore(a.device, b.device);
	});
	fShared.driveCount = fDrives.size();
	fShared.panels = &fPanels;

	bool created = false;
	bool more = false;
	for (const DriveEntry& drive : fDrives) {
		DiscPanel* panel = NULL;
		for (DiscPanel* candidate : fPanels) {
			if (candidate->Drive() == drive.device)
				panel = candidate;
		}
		if (panel == NULL && created) {
			// one new panel at a time: each takes a moment to build, and the window should
			// stay alive between them
			more = true;
			continue;
		}
		if (panel == NULL) {
			// the panel that served no drive yet takes the first one
			for (DiscPanel* candidate : fPanels) {
				if (candidate->Drive().IsEmpty() && !candidate->Busy())
					panel = candidate;
			}
			if (panel != NULL)
				panel->SetDrive(drive.device);
			else {
				panel = _AddPanel(drive.device, false);
				created = true;
			}
		}
		fMisses.erase(drive.device);
		panel->SetDriveState(drive.name, drive.tray, fSettings.CanCloseTray(drive.name));
	}

	if (!fDrives.empty()) {
		std::vector<DiscPanel*> gone;
		for (DiscPanel* panel : fPanels) {
			if (panel->Drive().IsEmpty())
				continue;
			bool found = false;
			for (const DriveEntry& drive : fDrives)
				found = found || drive.device == panel->Drive();
			if (!found && ++fMisses[panel->Drive()] >= 2 && !panel->Busy())
				gone.push_back(panel);
		}
		for (DiscPanel* panel : gone) {
			fMisses.erase(panel->Drive());
			if (fPanels.size() > 1)
				_RemovePanel(panel);
		}
	}
	_Arrange();
	StartupLog(more ? "sync done, more to build" : "sync done");
	if (more)
		PostMessage(kMsgContinueSync);
}


void
MainWindow::_Arrange()
{
	// the tabs in drive order, the idle one last
	std::vector<DiscPanel*> order = fPanels;
	std::stable_sort(order.begin(), order.end(), [](DiscPanel* a, DiscPanel* b) {
		return DeviceBefore(a->Drive(), b->Drive());
	});
	if (order != fPanels) {
		DiscPanel* front = _Current();
		for (size_t i = fPanels.size(); i > 0; i--)
			_RemoveTab(i - 1, fPanels[i - 1]);
		for (DiscPanel* panel : order)
			_AddTab(panel);
		fPanels = order;
		for (size_t i = 0; i < fPanels.size(); i++) {
			if (fPanels[i] == front)
				fTabView->Select(i);
		}
	}
	fTabView->ShowStrip(fPanels.size() > 1);
	_UpdateTabs();
	DiscPanel* current = _Current();
	for (DiscPanel* panel : fPanels)
		panel->Selected(panel == current);
}


void
MainWindow::_UpdateTabs()
{
	// the album when a disc is in, the drive's name when not. Each tab gets what its label
	// needs; when they don't all fit, the longest are cut to a common width
	const BFont* font = be_plain_font;
	const float pad = DriveTabView::Padding();
	const float room = fTabView->StripWidth();
	const size_t count = fPanels.size();
	std::vector<BString> names(count), titles(count), suffixes(count);
	for (size_t i = 0; i < count; i++) {
		names[i] = _DriveLabel(fPanels[i]->Drive());
		fPanels[i]->SetNickname(names[i]);
		titles[i] = fPanels[i]->DiscTitle();
		float progress = fPanels[i]->Progress();
		if (progress >= 0)
			suffixes[i].SetToFormat(" %d%%", (int)(progress * 100));
	}
	auto total = [&](const std::vector<BString>& labels) {
		float sum = 0;
		for (const BString& label : labels)
			sum += font->StringWidth(label.String()) + pad;
		return sum;
	};
	std::vector<BString> labels(count);
	// first with the drive's name before the album, then the album alone
	for (int pass = 0; pass < 2; pass++) {
		for (size_t i = 0; i < count; i++) {
			if (titles[i].IsEmpty())
				labels[i] = names[i];
			else if (pass == 0 && !names[i].IsEmpty())
				labels[i] << names[i] << ": " << titles[i];
			else
				labels[i] = titles[i];
			labels[i] << suffixes[i];
		}
		if (total(labels) <= room)
			break;
		if (pass == 1) {
			// still too wide: the longest are cut to the width that makes the rest fit
			std::vector<float> wanted;
			float budget = room;
			for (size_t i = 0; i < count; i++) {
				const BString& base = titles[i].IsEmpty() ? names[i] : titles[i];
				wanted.push_back(font->StringWidth(base.String()));
				budget -= pad + font->StringWidth(suffixes[i].String());
			}
			std::vector<float> sorted(wanted);
			std::sort(sorted.begin(), sorted.end());
			float cap = std::max(budget / count, font->Size() * 3);
			float remaining = budget;
			for (size_t k = 0; k < sorted.size(); k++) {
				const float left = sorted.size() - k;
				if (sorted[k] * left <= remaining)
					remaining -= sorted[k];
				else {
					cap = std::max(remaining / left, font->Size() * 3);
					break;
				}
			}
			for (size_t i = 0; i < count; i++) {
				BString base = titles[i].IsEmpty() ? names[i] : titles[i];
				font->TruncateString(&base, B_TRUNCATE_END, cap);
				labels[i] = base;
				labels[i] << suffixes[i];
			}
		}
	}
	for (size_t i = 0; i < fPanels.size(); i++) {
		BTab* tab = fTabView->TabAt(i);
		BString tip = fPanels[i]->DriveModel();
		const BString nickname = _DriveLabel(fPanels[i]->Drive());
		if (tip.IsEmpty())
			tip = fPanels[i]->Drive();
		// the nickname only when it says something the model doesn't (spacing aside)
		BString plainNick(nickname), plainTip(tip);
		plainNick.RemoveAll(" ");
		plainTip.RemoveAll(" ");
		if (!nickname.IsEmpty() && plainNick.ICompare(plainTip) != 0)
			tip << " (" << nickname << ")";
		fTabView->SetTip(i, tip.String());
		if (tab != NULL && labels[i] != tab->Label()) {
			tab->SetLabel(labels[i]);
			fTabView->Invalidate();
		}
	}
	_SyncDrivesMenu();
}


void
MainWindow::WindowActivated(bool active)
{
	BWindow::WindowActivated(active);
	if (active && fTabView != NULL && !fPanels.empty()) {
		_Current()->CheckDiscStillThere();
		PostMessage(kMsgSyncPanels);
	}
}


void
MainWindow::FrameResized(float width, float height)
{
	BWindow::FrameResized(width, height);
	if (fTabView != NULL)
		_UpdateTabs();
}


// Every drive is in the Drives menu, so none is lost when the window is too narrow for its tabs.
void
MainWindow::_SyncDrivesMenu()
{
	if (KeyMenuBar() == NULL)
		return;
	if (fDrivesMenu == NULL) {
		BMenuItem* item = KeyMenuBar()->FindItem(B_TRANSLATE("Drives"));
		if (item == NULL)
			return;
		fDrivesMenu = item->Submenu();
	}
	// one drive or several: the menu is named for what it holds
	if (BMenuItem* title = fDrivesMenu->Superitem()) {
		const char* name = fPanels.size() > 1 ? B_TRANSLATE("Drives") : B_TRANSLATE("Drive");
		if (strcmp(title->Label(), name) != 0)
			title->SetLabel(name);
	}
	// the drives, then the trays, then a separator and the place their settings are
	if (fDrivesMenu->CountItems() != (int32)fPanels.size() + 6) {
		fDrivesMenu->RemoveItems(0, fDrivesMenu->CountItems(), true);
		for (size_t i = 0; i < fPanels.size(); i++) {
			BMessage* message = new BMessage(kMsgGoToDrive);
			message->AddInt32("index", i);
			fDrivesMenu->AddItem(new BMenuItem("", message, i < 9 ? '1' + i : 0));
		}
		fDrivesMenu->AddSeparatorItem();
		fDrivesMenu->AddItem(new BMenuItem(B_TRANSLATE("Open tray"), new BMessage(kMsgOpenTrays)));
		fDrivesMenu->AddItem(new BMenuItem(B_TRANSLATE("Close tray"),
			new BMessage(kMsgCloseTrays)));
		fDrivesMenu->AddSeparatorItem();
		BMessage* prefs = new BMessage(kMsgSetupPrefs);
		prefs->AddInt32("tab", 6);		// Drive, the last of Preferences' tabs
		fDrivesMenu->AddItem(new BMenuItem(B_TRANSLATE("Drive preferences" B_UTF8_ELLIPSIS),
			prefs));
		fDrivesMenu->AddItem(new BMenuItem(B_TRANSLATE("Drive report" B_UTF8_ELLIPSIS),
			new BMessage(kMsgDrivesReport)));
		fDrivesMenu->SetTargetForItems(this);
	}
	// "all" trays only means something with more than one drive
	const bool several = fPanels.size() > 1;
	if (BMenuItem* open = KeyMenuBar()->FindItem(kMsgOpenTrays)) {
		const char* label = several ? B_TRANSLATE("Open all trays") : B_TRANSLATE("Open tray");
		if (strcmp(open->Label(), label) != 0)
			open->SetLabel(label);
	}
	if (BMenuItem* close = KeyMenuBar()->FindItem(kMsgCloseTrays)) {
		const char* label = several ? B_TRANSLATE("Close all trays") : B_TRANSLATE("Close tray");
		if (strcmp(close->Label(), label) != 0)
			close->SetLabel(label);
	}
	if (BMenuItem* report = KeyMenuBar()->FindItem(kMsgDrivesReport)) {
		const char* label = several ? B_TRANSLATE("Report on all drives" B_UTF8_ELLIPSIS)
			: B_TRANSLATE("Drive report" B_UTF8_ELLIPSIS);
		if (strcmp(report->Label(), label) != 0)
			report->SetLabel(label);
	}
	for (size_t i = 0; i < fPanels.size(); i++) {
		BMenuItem* item = fDrivesMenu->ItemAt(i);
		BTab* tab = fTabView->TabAt(i);
		if (item == NULL || tab == NULL)
			continue;
		// the whole name and album, whatever the tab can show
		BString label = _DriveLabel(fPanels[i]->Drive());
		if (!label.IsEmpty() && !fPanels[i]->DiscTitle().IsEmpty())
			label << ": ";
		label << fPanels[i]->DiscTitle();
		if (label.IsEmpty())
			label = B_TRANSLATE("Drive");
		if (label != item->Label())
			item->SetLabel(label);
		item->SetMarked(fTabView->Selection() == (int32)i);
	}
}


// The Disc menu's checks belong to the tab in front.
void
MainWindow::MenusBeginning()
{
	BWindow::MenusBeginning();
	DiscPanel* panel = _Current();
	BMenuItem* rip = KeyMenuBar()->FindItem(kMsgToggleAutoRip);
	if (rip != NULL) {
		rip->SetMarked(panel->AutoRipOn() && fDrives.size() <= 1);
		// one disc at a time can be watched, so it is for a single drive only
		rip->SetEnabled(fDrives.size() <= 1);
	}
	// a tray can't be opened under a rip: only when some drive has nothing running
	BMenuItem* open = KeyMenuBar()->FindItem(kMsgOpenTrays);
	if (open != NULL) {
		bool any = false;
		for (DiscPanel* each : fPanels)
			any = any || (!each->Busy() && !each->Drive().IsEmpty());
		open->SetEnabled(any);
	}
}


bool
MainWindow::QuitRequested()
{
	if (fDriveWidgets != NULL) {
		fDriveWidgets->Dismiss();
		fDriveWidgets = NULL;
	}
	if (fMonitor != NULL) {
		fMonitor->Dismiss();
		fMonitor = NULL;
	}
	if (fUnverified != NULL && fUnverified->Lock()) {
		fUnverified->Quit();
		fUnverified = NULL;
	}
	for (DiscPanel* panel : fPanels) {
		if (!panel->PrepareToQuit())
			return false;
	}
	return true;
}


// Any click or key press in the window means someone is looking, so the disc waits for them.
void
MainWindow::DispatchMessage(BMessage* message, BHandler* target)
{
	_Current()->NoteActivity(message);
	BWindow::DispatchMessage(message, target);
}
