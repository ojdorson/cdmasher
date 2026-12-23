#include "UnverifiedTracks.h"
#include "ClearRows.h"

#include <Alert.h>
#include <Autolock.h>
#include <Button.h>
#include <Catalog.h>
#include <Entry.h>
#include <File.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <OS.h>
#include <Path.h>
#include <ScrollView.h>
#include <SplitView.h>
#include <StringItem.h>

#include <map>
#include <set>
#include <string>

#include <ColumnListView.h>
#include <ColumnTypes.h>

#include <time.h>

#include "RecordCheck.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "UnverifiedTracks"


static const time_t kDay = 24 * 60 * 60;
static const time_t kCheckEvery = 7 * kDay;
static const int64 kMostBytes = 200LL * 1024 * 1024;


struct RecheckRequest {
	BMessenger	target;
	bool		force;
	bool		accurateRip;
	bool		ctdb;
};


static int32
RecheckThread(void* data)
{
	RecheckRequest* request = static_cast<RecheckRequest*>(data);
	int32 looked = 0, verified = 0;
	const time_t now = time(NULL);
	for (TrackRecord record : AllRecords()) {
		if (!request->force && record.checked != 0 && now - record.checked < kCheckEvery)
			continue;
		const RecheckOutcome outcome = RecheckRecord(record, request->accurateRip,
			request->ctdb);
		looked++;
		if (outcome.verified) {
			verified++;
			MarkRecordVerified(record, outcome);
			RemoveRecord(record.discID, record.trackNumber);
			BMessage found(kMsgRecheckVerified);
			found.AddString("disc", record.discID);
			found.AddInt32("track", record.trackNumber);
			found.AddString("album", record.album);
			found.AddString("title", record.title);
			found.AddString("by", outcome.by);
			found.AddInt32("confidence", outcome.confidence);
			request->target.SendMessage(&found);
		} else if (outcome.asked) {
			record.checked = now;
			SaveRecord(record);
		}
		snooze(2000000);
	}
	BMessage ended(kMsgRecheckEnded);
	ended.AddInt32("looked", looked);
	ended.AddInt32("verified", verified);
	request->target.SendMessage(&ended);
	delete request;
	return 0;
}


void
StartRecheck(const BMessenger& target, bool force, bool useAccurateRip, bool useCTDB)
{
	RecheckRequest* request = new RecheckRequest{ target, force, useAccurateRip, useCTDB };
	thread_id thread = spawn_thread(RecheckThread, "recheck unverified", B_LOW_PRIORITY, request);
	if (thread < 0) {
		delete request;
		return;
	}
	resume_thread(thread);
}


std::vector<TrackRecord>
RecordsToConsiderRemoving()
{
	std::vector<TrackRecord> all = AllRecords();	// newest first
	std::vector<TrackRecord> old;
	int64 total = 0;
	for (const TrackRecord& record : all)
		total += RecordBytes(record);
	// only size triggers this, never age: from the oldest, while the whole is too big
	for (size_t i = all.size(); i > 0; i--) {
		const TrackRecord& record = all[i - 1];
		if (total > kMostBytes) {
			old.push_back(record);
			total -= RecordBytes(record);
		}
	}
	return old;
}


enum {
	kMsgForget = 'fgRc',
	kMsgRefreshList = 'rfLs',
	kMsgArtist = 'ulAr',
	kMsgAlbum = 'ulAl',
	kMsgSaveListAsk = 'svLs',
	kMsgSaveList = 'svLf'
};


// The records keep "Artist - Album" in one string.
static void
SplitAlbum(const BString& full, BString& artist, BString& album)
{
	const int32 at = full.FindFirst(" - ");
	if (at < 0) {
		artist = "";
		album = full;
		return;
	}
	full.CopyInto(artist, 0, at);
	full.CopyInto(album, at + 3, full.Length() - at - 3);
}


UnverifiedWindow::UnverifiedWindow(const BMessenger& owner)
	:
	BWindow(BRect(120, 120, 760, 420), B_TRANSLATE("Tracks that didn't verify"),
		B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fOwner(owner)
{
	const float em = be_plain_font->Size();
	fList = new BColumnListView("tracks", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Album"), em * 22, em * 10, em * 60,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Track"), em * 14, em * 6, em * 40,
		B_TRUNCATE_END), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Drives"), em * 6, em * 4, em * 10,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Copy"), em * 5, em * 3, em * 8,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 3);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Last tried"), em * 9, em * 6, em * 14,
		B_TRUNCATE_END), 4);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Size"), em * 7, em * 5, em * 12,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 5);
	fList->SetSelectionMode(B_MULTIPLE_SELECTION_LIST);
	fList->SetExplicitMinSize(BSize(em * 40, em * 12));

	fArtists = new BListView("artists");
	fArtists->SetSelectionMessage(new BMessage(kMsgArtist));
	fAlbums = new BListView("albums");
	fAlbums->SetSelectionMessage(new BMessage(kMsgAlbum));
	BScrollView* artistScroll = new BScrollView("artists scroll", fArtists, 0, false, true);
	BScrollView* albumScroll = new BScrollView("albums scroll", fAlbums, 0, false, true);
	artistScroll->SetExplicitMinSize(BSize(em * 8, em * 4));
	albumScroll->SetExplicitMinSize(BSize(em * 8, em * 4));
	// both dividers can be moved
	BSplitView* lists = new BSplitView(B_HORIZONTAL, 0);
	lists->AddChild(artistScroll, 1);
	lists->AddChild(albumScroll, 2);
	BSplitView* panes = new BSplitView(B_VERTICAL, 0);
	panes->AddChild(lists, 1);
	panes->AddChild(fList, 3);

	BButton* forget = new BButton("forget", B_TRANSLATE("Forget selected"),
		new BMessage(kMsgForget));
	BButton* recheck = new BButton("recheck", B_TRANSLATE("Look again now"),
		new BMessage(kMsgRecheckNow));
	recheck->SetTarget(owner);
	BButton* save = new BButton("save", B_TRANSLATE("Save list" B_UTF8_ELLIPSIS),
		new BMessage(kMsgSaveListAsk));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(panes)
		.AddGroup(B_HORIZONTAL)
			.Add(recheck)
			.Add(save)
			.AddGlue()
			.Add(forget)
		.End();
	Refresh();
}


UnverifiedWindow::~UnverifiedWindow()
{
	delete fSavePanel;
}


void
UnverifiedWindow::Refresh()
{
	// the main window calls this from its own thread
	BAutolock lock(this);
	if (!lock.IsLocked())
		return;
	fRecords = AllRecords();
	fFilling = true;
	std::set<std::string> artists;
	for (const TrackRecord& record : fRecords) {
		BString artist, album;
		SplitAlbum(record.album, artist, album);
		artists.insert(artist.String());
	}
	fArtists->MakeEmpty();
	fArtists->AddItem(new BStringItem(B_TRANSLATE("All artists")));
	int32 select = 0;
	for (const std::string& artist : artists) {
		if (BString(artist.c_str()) == fArtistChoice)
			select = fArtists->CountItems();
		fArtists->AddItem(new BStringItem(artist.empty() ? B_TRANSLATE("(no artist)")
			: artist.c_str()));
	}
	if (select == 0)
		fArtistChoice = "";
	fArtists->Select(select);
	fFilling = false;
	_FillAlbums();
}


void
UnverifiedWindow::_FillAlbums()
{
	fFilling = true;
	std::set<std::string> albums;
	for (const TrackRecord& record : fRecords) {
		BString artist, album;
		SplitAlbum(record.album, artist, album);
		if (fArtistChoice.IsEmpty() || artist == fArtistChoice)
			albums.insert(album.String());
	}
	fAlbums->MakeEmpty();
	fAlbums->AddItem(new BStringItem(B_TRANSLATE("All albums")));
	int32 select = 0;
	for (const std::string& album : albums) {
		if (BString(album.c_str()) == fAlbumChoice)
			select = fAlbums->CountItems();
		fAlbums->AddItem(new BStringItem(album.c_str()));
	}
	if (select == 0)
		fAlbumChoice = "";
	fAlbums->Select(select);
	fFilling = false;
	_FillTracks();
}


void
UnverifiedWindow::_FillTracks()
{
	ClearRows(fList);
	fShown.clear();
	for (const TrackRecord& record : fRecords) {
		BString artist, album;
		SplitAlbum(record.album, artist, album);
		if ((!fArtistChoice.IsEmpty() && artist != fArtistChoice)
				|| (!fAlbumChoice.IsEmpty() && album != fAlbumChoice))
			continue;
		fShown.push_back(record);
		BRow* row = new BRow();
		auto field = [&](int32 column, const BString& text) {
			row->SetField(new BStringField(text), column);
		};
		field(0, record.album);
		BString track;
		track << record.trackNumber << ". " << record.title;
		field(1, track);
		field(2, BString() << (int32)record.drives.size());
		field(3, BString() << record.copy);
		char when[32];
		struct tm local;
		time_t updated = record.updated;
		localtime_r(&updated, &local);
		strftime(when, sizeof(when), "%Y-%m-%d", &local);
		field(4, when);
		BString size;
		size.SetToFormat("%.1f MB", RecordBytes(record) / (1024.0 * 1024.0));
		field(5, size);
		fList->AddRow(row);
	}
}


// One entry for each disc, to take shopping.
void
UnverifiedWindow::_SaveList(BMessage* message)
{
	entry_ref directory;
	BString name;
	if (message->FindRef("directory", &directory) != B_OK
			|| message->FindString("name", &name) != B_OK)
		return;
	BPath path(&directory);
	path.Append(name.String());
	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK)
		return;
	std::map<std::string, std::vector<const TrackRecord*> > discs;
	for (const TrackRecord& record : fRecords)
		discs[std::string(record.album.String()) + "\t" + record.discID.String()].push_back(&record);
	BString text("Discs with tracks that didn't verify\n\n");
	for (const auto& disc : discs) {
		const TrackRecord& first = *disc.second[0];
		text << first.album << "\n";
		for (const TrackRecord* record : disc.second)
			text << "  " << record->trackNumber << ". " << record->title << "\n";
		std::set<std::string> drives;
		time_t latest = 0;
		for (const TrackRecord* record : disc.second) {
			for (const BString& drive : record->drives)
				drives.insert(drive.String());
			latest = std::max(latest, record->updated);
		}
		BString tried;
		for (const std::string& drive : drives)
			tried << (tried.IsEmpty() ? "" : ", ") << drive.c_str();
		char when[32];
		struct tm local;
		localtime_r(&latest, &local);
		strftime(when, sizeof(when), "%Y-%m-%d", &local);
		text << "  Tried in: " << (tried.IsEmpty() ? "-" : tried.String()) << "; last tried "
			<< when << "\n\n";
	}
	file.Write(text.String(), text.Length());
}


void
UnverifiedWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgForget:
		{
			std::vector<size_t> chosen;
			BRow* row = NULL;
			while ((row = fList->CurrentSelection(row)) != NULL)
				chosen.push_back(fList->IndexOf(row));
			if (chosen.empty())
				break;
			BString text;
			text.SetToFormat(chosen.size() == 1 ? B_TRANSLATE("Forget %d track? What was learned "
				"about it from your drives is deleted. The ripped files are not touched.")
				: B_TRANSLATE("Forget %d tracks? What was learned about them from your drives "
				"is deleted. The ripped files are not touched."), (int)chosen.size());
			BAlert* alert = new BAlert("forget", text, B_TRANSLATE("Cancel"),
				B_TRANSLATE("Forget"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() != 1)
				break;
			for (size_t index : chosen) {
				if (index < fShown.size())
					RemoveRecord(fShown[index].discID, fShown[index].trackNumber);
			}
			Refresh();
			break;
		}

		case kMsgArtist:
		{
			const int32 index = fArtists->CurrentSelection();
			if (fFilling || index < 0)
				break;
			BStringItem* item = static_cast<BStringItem*>(fArtists->ItemAt(index));
			fArtistChoice = index == 0 ? "" : BString(item->Text());
			if (fArtistChoice == B_TRANSLATE("(no artist)"))
				fArtistChoice = "";
			fAlbumChoice = "";
			_FillAlbums();
			break;
		}

		case kMsgAlbum:
		{
			const int32 index = fAlbums->CurrentSelection();
			if (fFilling || index < 0)
				break;
			BStringItem* item = static_cast<BStringItem*>(fAlbums->ItemAt(index));
			fAlbumChoice = index == 0 ? "" : BString(item->Text());
			_FillTracks();
			break;
		}

		case kMsgSaveListAsk:
			if (fSavePanel == NULL) {
				fSavePanel = new BFilePanel(B_SAVE_PANEL, new BMessenger(this), NULL, 0, false,
					new BMessage(kMsgSaveList));
			}
			fSavePanel->SetSaveText("Discs to find better copies of.txt");
			fSavePanel->Show();
			break;

		case kMsgSaveList:
			_SaveList(message);
			break;

		default:
			BWindow::MessageReceived(message);
	}
}


bool
UnverifiedWindow::QuitRequested()
{
	Hide();
	return false;
}
