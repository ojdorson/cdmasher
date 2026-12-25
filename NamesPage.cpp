#include "NamesPage.h"

#include <Button.h>
#include <Catalog.h>
#include <GridLayout.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <TextControl.h>

#include <math.h>
#include <string.h>

#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NamesPage"


enum {
	kMsgTyped = 'nmTy',
	kMsgTag = 'nmTg',
	kMsgStandard = 'nmSt'
};


// the album's, then the track's, then this release's
static const char* const kTags[] = { "{album artist}", "{album}", "{year}", "{genre}",
	"{disc}", "{track}", "{title}", "{artist}", "{composer}", "{length}", "{isrc}",
	"{label}", "{release date}", "{release year}", "{catalog}", "{country}", "{barcode}" };
static const int32 kTagsPerRow = 5;


NamesPage::NamesPage(const BMessenger& owner)
	:
	BGroupView(B_TRANSLATE("File names"), B_VERTICAL, B_USE_SMALL_SPACING),
	fOwner(owner)
{
	fAlbum = new BTextControl("album pattern", B_TRANSLATE("Albums:"), "", NULL);
	fCompilation = new BTextControl("compilation pattern", B_TRANSLATE("Compilations:"), "",
		NULL);
	fAlbum->SetModificationMessage(new BMessage(kMsgTyped));
	fCompilation->SetModificationMessage(new BMessage(kMsgTyped));
	fAlbum->TextView()->SetExplicitMinSize(BSize(be_plain_font->Size() * 26, B_SIZE_UNSET));
	fLast = fAlbum;

	auto example = []() {
		BStringView* view = new BStringView("example", "");
		view->SetTruncation(B_TRUNCATE_MIDDLE);
		view->SetExplicitMinSize(BSize(be_plain_font->Size() * 10, B_SIZE_UNSET));
		view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		return view;
	};
	fAlbumExample = example();
	fCompilationExample = example();

	BGridLayout* tags = new BGridLayout(B_USE_SMALL_SPACING,
		ceilf(be_plain_font->Size() / 6));
	BView* tagView = new BView("tags", 0);
	tagView->SetLayout(tags);
	int32 count = 0;
	for (const char* tag : kTags) {
		BMessage* message = new BMessage(kMsgTag);
		message->AddString("tag", tag);
		BButton* button = new BButton(tag, tag, message);
		button->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		fTags.push_back(button);
		tags->AddView(button, count % kTagsPerRow, count / kTagsPerRow);
		count++;
	}
	fStandard = new BButton("standard", B_TRANSLATE("Default"),
		new BMessage(kMsgStandard));

	tagView->SetExplicitAlignment(BAlignment(B_ALIGN_LEFT, B_ALIGN_TOP));
	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(new WrappedText(B_TRANSLATE("How new files are named inside each format's "
			"folder. A slash starts a folder.")))
		.AddGrid(B_USE_SMALL_SPACING, B_USE_HALF_ITEM_SPACING)
			.Add(fAlbum->CreateLabelLayoutItem(), 0, 0)
			.Add(fAlbum->CreateTextViewLayoutItem(), 1, 0)
			.Add(fAlbumExample, 1, 1)
			.Add(fCompilation->CreateLabelLayoutItem(), 0, 2)
			.Add(fCompilation->CreateTextViewLayoutItem(), 1, 2)
			.Add(fCompilationExample, 1, 3)
			.Add(new WrappedText(B_TRANSLATE("Click a tag to put it where the cursor is:")), 1, 4)
			.Add(tagView, 1, 5)
		.End()
		.Add(new WrappedText(B_TRANSLATE("On multiple-disc sets, {track} reads like 1-01 "
			"unless the name has {disc}; sets of ten discs or more use 01-01. A tag with "
			"nothing to show is left out, with its brackets. Files already saved aren't "
			"renamed.")))
		.AddGroup(B_HORIZONTAL)
			.Add(fStandard)
			.AddGlue()
		.End()
		.AddGlue();

	_SetPatterns(NamePatterns());
	fSample.artist = B_TRANSLATE("Artist");
	fSample.title = B_TRANSLATE("Album");
	fSample.year = "1989";
	fSample.genre = B_TRANSLATE("Genre");
	fTrack.number = 1;
	fTrack.title = B_TRANSLATE("Title");
	fTrack.length = 213000000;
	fSample.releaseDate = "1995";
	fSample.label = B_TRANSLATE("Label");
	fSample.catalog = "ABC 123";
	_ShowExamples();
}


void
NamesPage::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fAlbum->SetTarget(this);
	fCompilation->SetTarget(this);
	for (BButton* button : fTags)
		button->SetTarget(this);
	fStandard->SetTarget(this);
}


void
NamesPage::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgTyped:
			_Changed();
			break;

		case kMsgTag:
			_Insert(message->GetString("tag", ""));
			break;

		case kMsgStandard:
			_SetPatterns(NamePatterns());
			_Changed();
			break;

		default:
			BGroupView::MessageReceived(message);
	}
}


void
NamesPage::Update(BMessage* message)
{
	NamePatterns patterns;
	patterns.album = message->GetString("album pattern", patterns.album.String());
	patterns.compilation = message->GetString("compilation pattern",
		patterns.compilation.String());
	// anything half typed stays unless the owner's patterns have changed
	if (patterns.album != fSent.album || patterns.compilation != fSent.compilation) {
		fSent = patterns;
		_SetPatterns(patterns);
	}

	if (message->HasString("sample album")) {
		fSample.artist = message->GetString("sample artist", "");
		fSample.title = message->GetString("sample album", "");
		fSample.year = message->GetString("sample year", "");
		fSample.genre = message->GetString("sample genre", "");
		fTrack.title = message->GetString("sample title", "");
		fTrack.artist = message->GetString("sample track artist", "");
		fTrack.composer = message->GetString("sample composer", "");
		fTrack.isrc = message->GetString("sample isrc", "");
		fTrack.length = message->GetInt64("sample length", 0);
		fSample.releaseDate = message->GetString("sample release date", "");
		fSample.label = message->GetString("sample label", "");
		fSample.catalog = message->GetString("sample catalog", "");
		fSample.country = message->GetString("sample country", "");
		fSample.barcode = message->GetString("sample barcode", "");
	}
	_ShowExamples();
}


void
NamesPage::_SetPatterns(const NamePatterns& patterns)
{
	for (BTextControl* field : { fAlbum, fCompilation }) {
		const BString& text = field == fAlbum ? patterns.album : patterns.compilation;
		field->SetText(text.String());
		field->TextView()->Select(text.Length(), text.Length());
	}
}


void
NamesPage::_Insert(const char* tag)
{
	if (fAlbum->TextView()->IsFocus())
		fLast = fAlbum;
	else if (fCompilation->TextView()->IsFocus())
		fLast = fCompilation;

	BTextView* text = fLast->TextView();
	int32 start, end;
	text->GetSelection(&start, &end);
	// taking the focus selects everything, so the cursor is put back after
	if (!text->IsFocus())
		text->MakeFocus();
	text->Select(start, end);
	text->Delete();
	text->Insert(start, tag, strlen(tag));
	text->Select(start + strlen(tag), start + strlen(tag));
	_Changed();
}


void
NamesPage::_Changed()
{
	NamePatterns patterns = fSent;
	if (IsUsablePattern(fAlbum->Text()))
		patterns.album = fAlbum->Text();
	if (IsUsablePattern(fCompilation->Text()))
		patterns.compilation = fCompilation->Text();
	if (patterns.album != fSent.album || patterns.compilation != fSent.compilation) {
		fSent = patterns;
		BMessage message(kMsgPrefsNames);
		message.AddString("album pattern", patterns.album);
		message.AddString("compilation pattern", patterns.compilation);
		fOwner.SendMessage(&message);
	}
	_ShowExamples();
}


void
NamesPage::_ShowExamples()
{
	for (bool compilation : { false, true }) {
		const char* pattern = (compilation ? fCompilation : fAlbum)->Text();
		BStringView* view = compilation ? fCompilationExample : fAlbumExample;
		BString text;
		if (!IsUsablePattern(pattern))
			text = B_TRANSLATE("Not used: it needs a folder, and {track} in the file name.");
		else {
			Album album = fSample;
			album.compilation = compilation;
			NamePatterns patterns;
			(compilation ? patterns.compilation : patterns.album) = pattern;
			text = RelativePath(album, fTrack, "flac", false, patterns);
		}
		view->SetText(text);
		view->SetToolTip(text.String());
	}
}
