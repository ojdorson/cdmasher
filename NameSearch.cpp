#include "NameSearch.h"
#include "ClearRows.h"

#include <Button.h>
#include <CheckBox.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <TextControl.h>

#include <ColumnListView.h>
#include <ColumnTypes.h>

#include <ctype.h>
#include <vector>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NameSearch"


enum {
	kMsgSearch = 'nsSr',
	kMsgUse = 'nsUs',
	kMsgPicked = 'nsPk',
	kMsgResults = 'nsRs',
	kMsgOthers = 'nsOt'
};


// a result row that knows which hit it shows, whatever order the list is sorted in
class HitRow : public BRow {
public:
	HitRow(int32 hit) : BRow(), fHit(hit) {}
	int32 Hit() const { return fHit; }

private:
	int32	fHit;
};


struct SearchRequest {
	BMessenger			target;
	int32				generation;
	BString				artist;
	BString				title;
	int32				trackCount;
	std::vector<bigtime_t>	trackLengths;
	bool				useDiscogs;
};


static int32
SearchThread(void* data)
{
	SearchRequest* request = static_cast<SearchRequest*>(data);
	std::vector<NameHit>* hits = new std::vector<NameHit>;
	status_t status = SearchByName(request->artist, request->title, request->trackCount,
		request->trackLengths, *hits);
	if (request->useDiscogs) {
		std::vector<NameHit> more;
		const status_t discogsStatus = SearchDiscogsByName(request->artist, request->title,
			more);
		hits->insert(hits->end(), more.begin(), more.end());
		if (discogsStatus == B_OK)
			status = B_OK;
		else if (status != B_OK && status != B_ENTRY_NOT_FOUND
				&& discogsStatus == B_ENTRY_NOT_FOUND)
			status = B_ENTRY_NOT_FOUND;
	}
	BMessage reply(kMsgResults);
	reply.AddInt32("generation", request->generation);
	reply.AddInt32("status", status);
	reply.AddPointer("hits", hits);
	request->target.SendMessage(&reply);
	delete request;
	return 0;
}


static bool
IsHex(char c)
{
	return isxdigit((unsigned char)c) != 0;
}


// A MusicBrainz release ID or the address of its page, or a Discogs release (its address, or
// the number alone, with or without the "r" and brackets Discogs puts round it), as the value
// the owner expects: the MusicBrainz ID, or "discogs:" and the number.
static bool
ParseReleaseID(const BString& input, BString& release)
{
	BString text(input);
	text.Trim();
	for (int32 i = 0; i + 36 <= text.Length(); i++) {
		bool match = true;
		for (int32 k = 0; k < 36 && match; k++) {
			const char c = text[i + k];
			match = (k == 8 || k == 13 || k == 18 || k == 23) ? c == '-' : IsHex(c);
		}
		if (match) {
			text.CopyInto(release, i, 36);
			release.ToLower();
			return true;
		}
	}
	BString digits;
	const int32 at = text.IFindFirst("/release/");
	if (at >= 0) {
		for (int32 i = at + 9; i < text.Length() && isdigit((unsigned char)text[i]); i++)
			digits << text[i];
	} else if (text.IFindFirst("discogs.com") < 0) {
		text.RemoveAll("[");
		text.RemoveAll("]");
		if (text.Length() > 1 && (text[0] == 'r' || text[0] == 'R'))
			text.Remove(0, 1);
		bool all = !text.IsEmpty();
		for (int32 i = 0; i < text.Length(); i++)
			all = all && isdigit((unsigned char)text[i]);
		if (all)
			digits = text;
	}
	if (digits.IsEmpty())
		return false;
	release = "discogs:";
	release << digits;
	return true;
}


static BString
LengthText(bigtime_t length)
{
	if (length <= 0)
		return "";
	const int32 seconds = (int32)((length + 500000) / 1000000);
	BString text;
	text.SetToFormat("%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
	return text;
}


NameSearchWindow::NameSearchWindow(const BMessenger& owner, const BString& artist,
	const BString& title, int32 trackCount, const std::vector<bigtime_t>& trackLengths,
	bool useDiscogs)
	:
	BWindow(BRect(140, 140, 840, 560), B_TRANSLATE("Search by name or ID"),
		B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fOwner(owner),
	fUseDiscogs(useDiscogs),
	fTrackCount(trackCount),
	fTrackLengths(trackLengths)
{
	const float em = be_plain_font->Size();
	fArtist = new BTextControl("artist", B_TRANSLATE("Artist:"), artist, NULL);
	fTitle = new BTextControl("title", B_TRANSLATE("Album or track:"), title, NULL);
	fID = new BTextControl("id", B_TRANSLATE("Release ID:"), "", NULL);
	fID->SetToolTip(B_TRANSLATE("Paste a MusicBrainz or Discogs release ID or web address to "
		"use that exact release. Leave empty to search by name."));
	fSearch = new BButton("search", B_TRANSLATE("Search"), new BMessage(kMsgSearch));
	fSearch->MakeDefault(true);
	fUse = new BButton("use", B_TRANSLATE("Use this match"), new BMessage(kMsgUse));
	fUse->SetEnabled(false);
	fStatus = new BStringView("status", "");
	fStatus->SetTruncation(B_TRUNCATE_END);
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fShowOthers = new BCheckBox("others", "", new BMessage(kMsgOthers));
	fShowOthers->Hide();

	fList = new BColumnListView("results", B_NAVIGABLE, B_FANCY_BORDER);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Artist"), em * 14, em * 6, em * 40,
		B_TRUNCATE_END), 0);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Title"), em * 18, em * 6, em * 50,
		B_TRUNCATE_END), 1);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Date"), em * 7, em * 4, em * 12,
		B_TRUNCATE_END), 2);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Country"), em * 5, em * 3, em * 8,
		B_TRUNCATE_END), 3);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Tracks"), em * 5, em * 3, em * 8,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 4);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Length"), em * 5, em * 3, em * 8,
		B_TRUNCATE_END, B_ALIGN_RIGHT), 5);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Fits the disc"), em * 8, em * 5, em * 14,
		B_TRUNCATE_END), 6);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("From"), em * 6, em * 4, em * 10,
		B_TRUNCATE_END), 7);
	fList->SetSelectionMode(B_SINGLE_SELECTION_LIST);
	fList->SetSelectionMessage(new BMessage(kMsgPicked));
	fList->SetInvocationMessage(new BMessage(kMsgUse));
	fList->SetExplicitMinSize(BSize(em * 50, em * 14));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
			.Add(fArtist->CreateLabelLayoutItem(), 0, 0)
			.Add(fArtist->CreateTextViewLayoutItem(), 1, 0)
			.Add(fTitle->CreateLabelLayoutItem(), 0, 1)
			.Add(fTitle->CreateTextViewLayoutItem(), 1, 1)
			.Add(fID->CreateLabelLayoutItem(), 0, 2)
			.Add(fID->CreateTextViewLayoutItem(), 1, 2)
			.Add(fSearch, 2, 0, 1, 3)
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fStatus)
			.Add(fShowOthers)
		.End()
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(fUse)
		.End();
	fTitle->MakeFocus(true);
	if (!artist.IsEmpty() || !title.IsEmpty())
		_Search();
}


void
NameSearchWindow::_Search()
{
	// an ID names the exact release, so it needs no search
	if (!BString(fID->Text()).Trim().IsEmpty()) {
		BString release;
		if (!ParseReleaseID(fID->Text(), release)) {
			fStatus->SetText(B_TRANSLATE("That isn't a MusicBrainz or Discogs release ID or "
				"address."));
			return;
		}
		BMessage chosen(kMsgNameChosen);
		chosen.AddString("release", release);
		fOwner.SendMessage(&chosen);
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	if (BString(fArtist->Text()).Trim().IsEmpty() && BString(fTitle->Text()).Trim().IsEmpty())
		return;
	fGeneration++;
	fStatus->SetText(B_TRANSLATE("Searching" B_UTF8_ELLIPSIS));
	fSearch->SetEnabled(false);
	SearchRequest* request = new SearchRequest{ BMessenger(this), fGeneration, fArtist->Text(),
		fTitle->Text(), fTrackCount, fTrackLengths, fUseDiscogs };
	resume_thread(spawn_thread(SearchThread, "name search", B_NORMAL_PRIORITY, request));
}


void
NameSearchWindow::_Show(const std::vector<NameHit>& hits)
{
	fHits = hits;
	ClearRows(fList);
	// when some fit the disc, those are what is shown; the others are one click away
	int32 fitting = 0, measured = 0;
	for (const NameHit& hit : fHits) {
		fitting += hit.fits ? 1 : 0;
		measured += hit.discogs ? 0 : 1;
	}
	const bool filtering = fitting > 0 && fitting < measured;
	if (filtering) {
		BString label;
		label.SetToFormat(B_TRANSLATE("Also show the %d that don't fit the disc"),
			(int)(measured - fitting));
		fShowOthers->SetLabel(label.String());
		if (fShowOthers->IsHidden())
			fShowOthers->Show();
	} else if (!fShowOthers->IsHidden())
		fShowOthers->Hide();
	for (size_t index = 0; index < fHits.size(); index++) {
		const NameHit& hit = fHits[index];
		if (filtering && !hit.discogs && !hit.fits && fShowOthers->Value() != B_CONTROL_ON)
			continue;
		BRow* row = new HitRow((int32)index);
		row->SetField(new BStringField(hit.artist), 0);
		row->SetField(new BStringField(hit.title), 1);
		row->SetField(new BStringField(hit.date), 2);
		row->SetField(new BStringField(hit.country), 3);
		BString tracks;
		if (hit.tracks > 0)
			tracks << hit.tracks;
		row->SetField(new BStringField(tracks), 4);
		row->SetField(new BStringField(LengthText(hit.length)), 5);
		BString fit;
		if (hit.fits)
			fit = B_TRANSLATE("length matches");
		else if (hit.sameCount)
			fit = B_TRANSLATE("track count");
		row->SetField(new BStringField(fit), 6);
		row->SetField(new BStringField(hit.discogs ? "Discogs" : "MusicBrainz"), 7);
		fList->AddRow(row);
	}
	_UpdateButtons();
}


void
NameSearchWindow::_UpdateButtons()
{
	fUse->SetEnabled(fList->CurrentSelection() != NULL);
}


void
NameSearchWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSearch:
			_Search();
			break;

		case kMsgResults:
		{
			std::vector<NameHit>* hits = NULL;
			message->FindPointer("hits", (void**)&hits);
			if (hits == NULL)
				break;
			if (message->GetInt32("generation", 0) == fGeneration) {
				const status_t status = message->GetInt32("status", B_ERROR);
				fSearch->SetEnabled(true);
				_Show(*hits);
				if (status == B_OK) {
					BString text;
					int32 fitting = 0, measured = 0;
					for (const NameHit& hit : *hits) {
						fitting += hit.fits ? 1 : 0;
						measured += hit.discogs ? 0 : 1;
					}
					if (fitting > 0 && fitting < measured) {
						text.SetToFormat(B_TRANSLATE("%d found, %d of them the length of this "
							"disc's tracks."), (int)hits->size(), (int)fitting);
					} else {
						text.SetToFormat(B_TRANSLATE("%d found. The ones that fit the disc's "
							"length are first."), (int)hits->size());
					}
					fStatus->SetText(text);
				} else {
					fStatus->SetText(status == B_ENTRY_NOT_FOUND
						? B_TRANSLATE("Nothing found for that. Try fewer words.")
						: B_TRANSLATE("Couldn't reach the lookup service."));
				}
			}
			delete hits;
			break;
		}

		case kMsgPicked:
			_UpdateButtons();
			break;

		case kMsgOthers:
			_Show(fHits);
			break;

		case kMsgUse:
		{
			BRow* row = fList->CurrentSelection();
			if (row == NULL)
				break;
			const int32 index = static_cast<HitRow*>(row)->Hit();
			if (index < 0 || index >= (int32)fHits.size())
				break;
			BMessage chosen(kMsgNameChosen);
			chosen.AddString("release", fHits[index].releaseID);
			fOwner.SendMessage(&chosen);
			PostMessage(B_QUIT_REQUESTED);
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}


bool
NameSearchWindow::QuitRequested()
{
	return true;
}
