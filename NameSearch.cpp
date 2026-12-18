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
};


static int32
SearchThread(void* data)
{
	SearchRequest* request = static_cast<SearchRequest*>(data);
	std::vector<NameHit>* hits = new std::vector<NameHit>;
	status_t status = SearchByName(request->artist, request->title, request->trackCount,
		request->trackLengths, *hits);
	BMessage reply(kMsgResults);
	reply.AddInt32("generation", request->generation);
	reply.AddInt32("status", status);
	reply.AddPointer("hits", hits);
	request->target.SendMessage(&reply);
	delete request;
	return 0;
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
	const BString& title, int32 trackCount, const std::vector<bigtime_t>& trackLengths)
	:
	BWindow(BRect(140, 140, 840, 560), B_TRANSLATE("Search MusicBrainz by name"),
		B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fOwner(owner),
	fTrackCount(trackCount),
	fTrackLengths(trackLengths)
{
	const float em = be_plain_font->Size();
	fArtist = new BTextControl("artist", B_TRANSLATE("Artist:"), artist, NULL);
	fTitle = new BTextControl("title", B_TRANSLATE("Album or track:"), title, NULL);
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
			.Add(fSearch, 2, 0, 1, 2)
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
	if (BString(fArtist->Text()).Trim().IsEmpty() && BString(fTitle->Text()).Trim().IsEmpty())
		return;
	fGeneration++;
	fStatus->SetText(B_TRANSLATE("Searching" B_UTF8_ELLIPSIS));
	fSearch->SetEnabled(false);
	SearchRequest* request = new SearchRequest{ BMessenger(this), fGeneration, fArtist->Text(),
		fTitle->Text(), fTrackCount, fTrackLengths };
	resume_thread(spawn_thread(SearchThread, "name search", B_NORMAL_PRIORITY, request));
}


void
NameSearchWindow::_Show(const std::vector<NameHit>& hits)
{
	fHits = hits;
	ClearRows(fList);
	// when some fit the disc, those are what is shown; the others are one click away
	int32 fitting = 0;
	for (const NameHit& hit : fHits)
		fitting += hit.fits ? 1 : 0;
	const bool filtering = fitting > 0 && fitting < (int32)fHits.size();
	if (filtering) {
		BString label;
		label.SetToFormat(B_TRANSLATE("Also show the %d that don't fit the disc"),
			(int)fHits.size() - (int)fitting);
		fShowOthers->SetLabel(label.String());
		if (fShowOthers->IsHidden())
			fShowOthers->Show();
	} else if (!fShowOthers->IsHidden())
		fShowOthers->Hide();
	for (size_t index = 0; index < fHits.size(); index++) {
		const NameHit& hit = fHits[index];
		if (filtering && !hit.fits && fShowOthers->Value() != B_CONTROL_ON)
			continue;
		BRow* row = new HitRow((int32)index);
		row->SetField(new BStringField(hit.artist), 0);
		row->SetField(new BStringField(hit.title), 1);
		row->SetField(new BStringField(hit.date), 2);
		row->SetField(new BStringField(hit.country), 3);
		BString tracks;
		tracks << hit.tracks;
		row->SetField(new BStringField(tracks), 4);
		row->SetField(new BStringField(LengthText(hit.length)), 5);
		BString fit;
		if (hit.fits)
			fit = B_TRANSLATE("length matches");
		else if (hit.sameCount)
			fit = B_TRANSLATE("track count");
		row->SetField(new BStringField(fit), 6);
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
					int32 fitting = 0;
					for (const NameHit& hit : *hits)
						fitting += hit.fits ? 1 : 0;
					if (fitting > 0 && fitting < (int32)hits->size()) {
						text.SetToFormat(B_TRANSLATE("%d found, %d of them the length of this "
							"disc's tracks."), (int)hits->size(), (int)fitting);
					} else {
						text.SetToFormat(B_TRANSLATE("%d found. The ones that fit the disc's "
							"length are first."), (int)hits->size());
					}
					fStatus->SetText(text);
				} else {
					fStatus->SetText(status == B_ENTRY_NOT_FOUND
						? B_TRANSLATE("MusicBrainz has nothing for that. Try fewer words.")
						: B_TRANSLATE("Couldn't reach MusicBrainz."));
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
