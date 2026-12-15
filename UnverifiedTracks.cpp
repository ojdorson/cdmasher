#include "UnverifiedTracks.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <OS.h>

#include <ColumnListView.h>
#include <ColumnTypes.h>

#include <time.h>

#include "RecordCheck.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "UnverifiedTracks"


static const time_t kDay = 24 * 60 * 60;
static const time_t kCheckEvery = 7 * kDay;
static const time_t kKeepFor = 365 * kDay;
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
	const time_t now = time(NULL);
	int64 total = 0;
	for (const TrackRecord& record : all)
		total += RecordBytes(record);
	// from the oldest: the ones a year old, then more while the whole is too big
	for (size_t i = all.size(); i > 0; i--) {
		const TrackRecord& record = all[i - 1];
		if (now - record.updated > kKeepFor || total > kMostBytes) {
			old.push_back(record);
			total -= RecordBytes(record);
		}
	}
	return old;
}


enum {
	kMsgForget = 'fgRc',
	kMsgRefreshList = 'rfLs'
};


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

	BButton* forget = new BButton("forget", B_TRANSLATE("Forget selected"),
		new BMessage(kMsgForget));
	BButton* recheck = new BButton("recheck", B_TRANSLATE("Look again now"),
		new BMessage(kMsgRecheckNow));
	recheck->SetTarget(owner);

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.Add(recheck)
			.AddGlue()
			.Add(forget)
		.End();
	Refresh();
}


void
UnverifiedWindow::Refresh()
{
	fList->Clear();
	for (const TrackRecord& record : AllRecords()) {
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


void
UnverifiedWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgForget:
		{
			std::vector<TrackRecord> all = AllRecords();
			std::vector<size_t> chosen;
			BRow* row = NULL;
			while ((row = fList->CurrentSelection(row)) != NULL)
				chosen.push_back(fList->IndexOf(row));
			if (chosen.empty())
				break;
			BString text;
			text.SetToFormat(B_TRANSLATE("Forget %d track(s)? What was learned about them "
				"from your drives is deleted. The ripped files are not touched."),
				(int)chosen.size());
			BAlert* alert = new BAlert("forget", text, B_TRANSLATE("Cancel"),
				B_TRANSLATE("Forget"), NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			if (alert->Go() != 1)
				break;
			for (size_t index : chosen) {
				if (index < all.size())
					RemoveRecord(all[index].discID, all[index].trackNumber);
			}
			Refresh();
			break;
		}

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
