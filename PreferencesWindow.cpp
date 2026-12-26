#include "PreferencesWindow.h"
#include "Lookup.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <Alert.h>
#include <Entry.h>
#include <Button.h>
#include <Url.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <ControlLook.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <SpaceLayoutItem.h>
#include <StringForSize.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <TextControl.h>
#include <TabView.h>
#include <GridLayout.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <Volume.h>
#include <VolumeRoster.h>

#include "DrivePage.h"
#include "DriveInfo.h"
#include "Indexes.h"
#include "NamesPage.h"
#include "GenreEditor.h"
#include "Process.h"
#include "Setup.h"
#include "Sources.h"
#include "GuideLink.h"
#include "UserGuideWindow.h"
#include "WrappedText.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PreferencesWindow"


enum {
	kMsgToggle = 'prTg',
	kMsgEdge = 'prEg',
	kMsgCoverName = 'prCn',
	kMsgDiscogsToken = 'prDt',
	kMsgDiscogsPage = 'prDp',
	kMsgRevert = 'prRv',
	kMsgDefaults = 'prDf',
	kMsgLookupChanged = 'prLc',
	kMsgEmailTyped = 'prEt'
};


static BStringView*
Heading(const char* text)
{
	BStringView* view = new BStringView(NULL, text);
	view->SetFont(be_bold_font);
	return view;
}


// a line of explanation
static WrappedText*
Note(const char* text)
{
	return new WrappedText(text);
}


// a line whose text changes and may be long
static BStringView*
Value(const char* name)
{
	BStringView* view = new BStringView(name, "");
	view->SetTruncation(B_TRUNCATE_MIDDLE);
	view->SetExplicitMinSize(BSize(be_plain_font->Size() * 20, B_SIZE_UNSET));
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	return view;
}


// a folder line that accepts a dropped folder
class DropField : public BStringView {
public:
	DropField(const BMessenger& owner, int32 format)
		:
		BStringView(NULL, ""),
		fOwner(owner),
		fFormat(format),
		fOver(false)
	{
		SetTruncation(B_TRUNCATE_MIDDLE);
		SetExplicitMinSize(BSize(be_plain_font->Size() * 20, B_SIZE_UNSET));
		SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	}

	virtual void Draw(BRect update)
	{
		if (fOver) {
			SetHighColor(tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), B_DARKEN_1_TINT));
			FillRect(Bounds());
		}
		SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
		SetLowColor(ViewColor());
		BStringView::Draw(update);
	}

	virtual void MessageReceived(BMessage* message)
	{
		entry_ref ref;
		if (message->what == B_SIMPLE_DATA && message->FindRef("refs", &ref) == B_OK) {
			BEntry entry(&ref, true);
			if (entry.IsDirectory()) {
				entry.GetRef(&ref);
				BMessage chosen('fldC');
				chosen.AddInt32("format", fFormat);
				chosen.AddRef("refs", &ref);
				fOwner.SendMessage(&chosen);
			}
			return;
		}
		BStringView::MessageReceived(message);
	}

	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
	{
		bool over = (transit == B_ENTERED_VIEW || transit == B_INSIDE_VIEW)
			&& drag != NULL && drag->what == B_SIMPLE_DATA;
		if (over != fOver) {
			fOver = over;
			Invalidate();
		}
	}

private:
	BMessenger	fOwner;
	int32		fFormat;
	bool		fOver;
};


// a Discogs token is 40 characters; a few more than that, plus its label
static float
TokenControlWidth()
{
	return be_plain_font->StringWidth(B_TRANSLATE("token:")) + be_plain_font->Size()
		+ be_plain_font->StringWidth("0") * 44;
}


PreferencesWindow::PreferencesWindow(const BMessenger& owner, bool welcome,
	const BMessage& offsets, const BMessage& names, const BMessage& sources,
	const BMessage& warmUpChoices, bool warmUpDefault, bool careful)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("CD Masher preferences"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fOwner(owner),
	fTabs(NULL)
{
	bigtime_t lap = system_time();
	auto trace = [&](const char* step) {
		if (getenv("CDMASHER_TRACE") == NULL)
			return;
		FILE* f = fopen("/tmp/cdm-trace.txt", "a");
		if (f != NULL) {
			fprintf(f, "preferences: %s took %d ms\n", step, (int)((system_time() - lap) / 1000));
			fclose(f);
		}
		lap = system_time();
	};
	BTabView* tabs = fTabs = new BTabView("tabs", B_WIDTH_FROM_LABEL);
	tabs->SetBorder(B_NO_BORDER);
	tabs->AddTab(_RippingPage());
	trace("ripping");
	tabs->AddTab(_LibraryPage());
	trace("library");
	fNames = new NamesPage(owner);
	tabs->AddTab(fNames);
	trace("names");
	tabs->AddTab(_ArtworkPage());
	trace("artwork");
	tabs->AddTab(_LookupPage());
	trace("lookup");
	tabs->AddTab(_GenresPage());
	trace("genres");
	tabs->AddTab(_VerificationPage());
	trace("verification");
	fDrivePage = new DrivePage(owner, offsets, names, sources, warmUpChoices, warmUpDefault, careful);
	tabs->AddTab(fDrivePage);
	trace("drive");

	WrappedText* greeting = Note(B_TRANSLATE("Welcome to CD Masher. Look through these "
		"tabs before your first rip."));
	greeting->SetFont(be_bold_font);

	BGroupView* header = new BGroupView(B_HORIZONTAL);
	BLayoutBuilder::Group<>(header->GroupLayout())
		.SetInsets(B_USE_WINDOW_SPACING, B_USE_WINDOW_SPACING, B_USE_WINDOW_SPACING, 0)
		.Add(greeting)
		.AddGlue();

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(0, 0, 0, B_USE_WINDOW_SPACING)
		.Add(header)
		.Add(tabs);
	if (!welcome) {
		// taken out altogether, so it leaves no gap
		header->RemoveSelf();
		delete header;
	}

	trace("assemble");
	// a little narrower than the widest tab would like, and adjustable from a little narrower
	// still to a quarter wider; never narrower than what the controls need
	tabs->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	BLayout* layout = GetLayout();
	const float least = ceilf(layout->MinSize().width);
	const float width = ceilf(least * 1.07f);
	layout->SetExplicitMinSize(BSize(least, B_SIZE_UNSET));
	layout->SetExplicitMaxSize(BSize(ceilf(width * 1.25f), B_SIZE_UNLIMITED));
	float height;
	layout->GetHeightForWidth(width, NULL, NULL, &height);
	ResizeTo(width - 1, ceilf(height) - 1);
	trace("fit");
	CenterOnScreen();
}


BView*
PreferencesWindow::_LibraryPage()
{
	BGridLayout* grid = new BGridLayout(B_USE_DEFAULT_SPACING,
		ceilf(be_plain_font->Size() / 6));
	BView* folders = new BView("folders", 0);
	folders->SetLayout(grid);
	static const Format kOrder[FORMAT_COUNT] = { FORMAT_FLAC, FORMAT_ALAC, FORMAT_MP3,
		FORMAT_AAC, FORMAT_VORBIS, FORMAT_OPUS, FORMAT_IMAGE, FORMAT_WAV };
	for (int32 row = 0; row < FORMAT_COUNT; row++) {
		Format format = kOrder[row];
		fFolders[format] = new DropField(fOwner, format);
		BMessage* message = new BMessage(kMsgPrefsChooseFolder);
		message->AddInt32("format", format);
		BButton* button = new BButton(FormatName(format),
			B_TRANSLATE("Folder" B_UTF8_ELLIPSIS), message);
		button->SetTarget(fOwner);
		grid->AddView(new BStringView(NULL, format == FORMAT_ALAC
			? B_TRANSLATE("Apple Lossless (ALAC)") : format == FORMAT_IMAGE
			? B_TRANSLATE("Whole-disc image (FLAC + cue)") : format == FORMAT_WAV
			? B_TRANSLATE("WAV (uncompressed)") : FormatName(format)), 0, row);
		grid->AddView(fFolders[format], 1, row);
		grid->AddView(button, 2, row);
	}
	grid->SetColumnWeight(1, 10);

	fLayout = Value("layout");
	BButton* model = new BButton("model", B_TRANSLATE("Choose folder" B_UTF8_ELLIPSIS),
		new BMessage(kMsgPrefsChooseModel));
	model->SetTarget(fOwner);
	fApplyLayout = new BCheckBox("apply layout",
		B_TRANSLATE("Use this folder's layout as the template for CD Masher's output folders"),
		new BMessage(kMsgPrefsApplyNew));
	fApplyLayout->SetTarget(fOwner);

	BView* page = new BView(B_TRANSLATE("Library"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("Where each format's files are saved. Albums get their own "
			"folders inside. If a folder is missing when you rip, you'll be asked for "
			"one. The whole-disc image is switched on in the main window.")))
		.Add(folders)
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Tracker layout")))
		.Add(Note(B_TRANSLATE("Arrange an album folder in Tracker, close its window, then "
			"choose it here. Only album folders get the layout.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fLayout, 10)
			.Add(model)
		.End()
		.Add(fApplyLayout)
		.AddGlue()
		.Add(_RestoreButtons(1));
	return page;
}



// the buttons that put one tab's settings back
BView*
PreferencesWindow::_RestoreButtons(int32 tab)
{
	BMessage* revert = new BMessage(kMsgRevert);
	revert->AddInt32("tab", tab);
	BMessage* defaults = new BMessage(kMsgDefaults);
	defaults->AddInt32("tab", tab);
	BGroupView* row = new BGroupView(B_HORIZONTAL, B_USE_DEFAULT_SPACING);
	row->GroupLayout()->AddItem(BSpaceLayoutItem::CreateGlue());
	if (tab == 1) {
		// everything here is personal, so the only way back is to start empty
		row->GroupLayout()->AddView(new BButton("clear", B_TRANSLATE("Clear all"), defaults));
		delete revert;
		return row;
	}
	row->GroupLayout()->AddView(new BButton("defaults", B_TRANSLATE("Defaults"), defaults));
	row->GroupLayout()->AddView(new BButton("revert", B_TRANSLATE("Revert"), revert));
	return row;
}


static BCheckBox*
Toggle(const char* key, const char* label)
{
	BMessage* message = new BMessage(kMsgToggle);
	message->AddString("key", key);
	return new BCheckBox(key, label, message);
}


BMenuField*
PreferencesWindow::_ChoiceField(const char* key)
{
	return new BMenuField(key, NULL, new BPopUpMenu(key));
}


BView*
PreferencesWindow::_RippingPage()
{
	fAutoRipBox = Toggle("autorip", B_TRANSLATE("Rip when a disc is inserted"));
	fAutoRipNote = Note(B_TRANSLATE("Available with a single drive only."));
	fAutoRipNote->Hide();
	fCarefulBox = Toggle("careful", B_TRANSLATE("Careful reading"));
	fCarefulBox->SetToolTip(B_TRANSLATE("Reads each track twice through paranoia and compares. "
		"Slower; the Drive tab has more about it."));
	fEjectBox = Toggle("eject", B_TRANSLATE("Eject the disc when done"));
	fEjectBox->Hide();	// chosen for each drive on the Drive tab
	fImageBox = Toggle("image", B_TRANSLATE("Save a whole-disc image"));
	fImageBox->SetToolTip(B_TRANSLATE("A FLAC file and CUE sheet of the entire disc. Its "
		"folder is on the Library tab."));
	fLosslessBox = Toggle("lossless on", B_TRANSLATE("Save lossless files"));
	fLossyBox = Toggle("lossy on", B_TRANSLATE("Save lossy files"));
	fLosslessFormat = _ChoiceField("lossless format");
	fLossyFormat = _ChoiceField("lossy format");
	fQuality = _ChoiceField("quality");
	static const Format kLossless[] = { FORMAT_FLAC, FORMAT_ALAC };
	static const Format kLossy[] = { FORMAT_MP3, FORMAT_AAC, FORMAT_VORBIS, FORMAT_OPUS };
	auto fill = [&](BMenuField* field, const Format* formats, int32 count, const char* key) {
		for (int32 i = 0; i < count; i++) {
			BMessage* message = new BMessage(kMsgEdge);
			message->AddString("key", key);
			message->AddInt32("edge", formats[i]);
			field->Menu()->AddItem(new BMenuItem(formats[i] == FORMAT_ALAC
				? B_TRANSLATE("Apple Lossless (ALAC)") : FormatName(formats[i]), message));
		}
		field->Menu()->SetTargetForItems(this);
	};
	fill(fLosslessFormat, kLossless, 2, "lossless format");
	fill(fLossyFormat, kLossy, 4, "lossy format");

	BPopUpMenu* menu = new BPopUpMenu("id3");
	for (const char* label : { "ID3v2.3", "ID3v2.3 + ID3v1" }) {
		BMessage* message = new BMessage(kMsgToggle);
		message->AddString("key", "id3v1");
		menu->AddItem(new BMenuItem(label, message));
	}
	menu->SetTargetForItems(this);
	menu->ItemAt(0)->SetMarked(true);
	fID3 = new BMenuField("id3", B_TRANSLATE("MP3 tag format:"), menu);
	fID3->SetToolTip(B_TRANSLATE("ID3v2.3 (recommended) holds everything, including the cover.\n"
		"Adding ID3v1 helps very old players, but it cuts text at 30 characters."));

	fExtraTags = new BCheckBox("extra tags",
		B_TRANSLATE("Include additional informational/organizational tags"),
		new BMessage(kMsgPrefsExtraTags));
	fExtraTags->SetTarget(fOwner);
	fExtraTags->SetToolTip(B_TRANSLATE("Written into the tags of every format: the MusicBrainz "
		"recording, track, artist and album-artist IDs, and the label, catalog number, "
		"barcode and country. The IDs are saved as attributes too."));
	fReplayGain = new BCheckBox("replay gain",
		B_TRANSLATE("Include ReplayGain (loudness) tags"),
		new BMessage(kMsgPrefsReplayGain));
	fReplayGain->SetTarget(fOwner);
	fReplayGain->SetToolTip(B_TRANSLATE("Track and album gain and peak, so players can even out "
		"the volume between tracks. Written into the tags of every format; the audio itself "
		"is never changed."));
	fBothNames = new BCheckBox("both names",
		B_TRANSLATE("Also write the Audio:/Media: twin of each attribute"),
		new BMessage(kMsgPrefsBothNames));
	fBothNames->SetTarget(fOwner);
	fBothNames->SetToolTip(B_TRANSLATE("Haiku apps disagree on whether artist, album, title and "
		"so on are named Audio: or Media:. With this on, each is saved under both names, so "
		"every app finds it. Turn it off to save only the names of Haiku's own audio file type."));
	fCueSheet = new BCheckBox("cue sheet", B_TRANSLATE("A cue sheet"),
		new BMessage(kMsgPrefsCueSheet));
	fCueSheet->SetTarget(fOwner);
	fCueSheet->SetToolTip(B_TRANSLATE("Lists the album's tracks in the standard .cue format, "
		"for players and tools that read one."));
	fAlbumLog = new BCheckBox("album log", B_TRANSLATE("A short rip log"),
		new BMessage(kMsgPrefsAlbumLog));
	fAlbumLog->SetTarget(fOwner);
	fAlbumLog->SetToolTip(B_TRANSLATE("The drive, the offset and a checksum for each track."));

	BView* page = new BView(B_TRANSLATE("Ripping"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("What a rip saves, and how it runs.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
			.Add(fLosslessBox, 0, 0)
			.Add(fLosslessFormat, 1, 0)
			.Add(fLossyBox, 0, 1)
			.Add(fLossyFormat, 1, 1)
			.Add(fQuality, 2, 1)
			.Add(fImageBox, 0, 2, 2)
		.End()
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.Add(fCarefulBox)
			.Add(fAutoRipBox)
			.Add(fEjectBox)
			.Add(fAutoRipNote)
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Tags")))
		.Add(fExtraTags)
		.Add(fReplayGain)
		.Add(fBothNames)
		.AddGroup(B_HORIZONTAL)
			.Add(fID3)
			.AddGlue()
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Also save, in each album folder")))
		.AddGroup(B_HORIZONTAL)
			.Add(fCueSheet)
			.Add(fAlbumLog)
			.AddGlue()
		.End()
		.Add(Note(B_TRANSLATE("The full log of every rip is kept in the cache. Library > Show Rip "
			"Logs opens it.")))
		.AddGlue()
		.Add(_RestoreButtons(0));
	return page;
}


static const int32 kEdges[] = { 0, 1200, 1000, 600, -1 };
static const char* kEdgeLabels[] = { B_TRANSLATE_MARK("Original size"),
	"1200 × 1200 px", "1000 × 1000 px", "600 × 600 px", B_TRANSLATE_MARK("Don't embed") };
static const int32 kQualities[] = { 95, 90, 80, 70 };
static const char* kQualityLabels[] = { B_TRANSLATE_MARK("Best (95%)"),
	B_TRANSLATE_MARK("High (90%)"), B_TRANSLATE_MARK("Good (80%)"),
	B_TRANSLATE_MARK("Smaller (70%)") };
static const int32 kLimits[] = { 0, 100, 250, 500, 1000, 2000, 5000 };
static const char* kLimitLabels[] = { B_TRANSLATE_MARK("No limit"), "100 KB", "250 KB",
	"500 KB", "1 MB", "2 MB", "5 MB" };


// a menu of choices, each sending its value under the key
BMenuField*
PreferencesWindow::_EdgeField(const char* key, const char* label, const int32* values,
	const char* const* labels, int32 count)
{
	BPopUpMenu* menu = new BPopUpMenu(key);
	for (int32 i = 0; i < count; i++) {
		BMessage* message = new BMessage(kMsgEdge);
		message->AddString("key", key);
		message->AddInt32("edge", values[i]);
		menu->AddItem(new BMenuItem(B_TRANSLATE_NOCOLLECT(labels[i]), message));
	}
	menu->SetTargetForItems(this);
	BMenuField* field = new BMenuField(key, label, menu);
	field->MenuBar()->SetExplicitMinSize(BSize(be_plain_font->Size() * 14, B_SIZE_UNSET));
	return field;
}


static void
Mark(BMenuField* field, int32 value)
{
	for (int32 i = 0; i < field->Menu()->CountItems(); i++) {
		int32 candidate = 0;
		field->Menu()->ItemAt(i)->Message()->FindInt32("edge", &candidate);
		if (candidate == value)
			field->Menu()->ItemAt(i)->SetMarked(true);
	}
}


BView*
PreferencesWindow::_ArtworkPage()
{
	fCoverCAA = Toggle("use caa", B_TRANSLATE("MusicBrainz (Cover Art Archive)"));
	fCoverITunes = Toggle("use itunes", B_TRANSLATE("iTunes"));
	fCoverDeezer = Toggle("use deezer", B_TRANSLATE("Deezer"));
	fCoverDiscogs = Toggle("use discogs", B_TRANSLATE("Discogs"));
	fDiscogsInfo = Toggle("use discogs info", B_TRANSLATE("Use Discogs"));
	fUpdates = Toggle("check updates", B_TRANSLATE("Check for a newer version of CD Masher"));
	fCoverFolder = Toggle("use folder cover", B_TRANSLATE("A picture already in the album folder"));
	fDiscogsToken = new BTextControl("discogs token", B_TRANSLATE("token:"), "", NULL);
	fDiscogsToken->TextView()->HideTyping(true);
	const float tokenWidth = TokenControlWidth();
	fDiscogsToken->SetExplicitMinSize(BSize(tokenWidth, B_SIZE_UNSET));
	fDiscogsToken->SetExplicitMaxSize(BSize(tokenWidth, B_SIZE_UNSET));
	fDiscogsPage = new BButton("discogs page", B_TRANSLATE("Get a token on Discogs" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDiscogsPage));
	fDiscogsPage->SetTarget(this);
	if (DiscogsHasOwnKey()) {
		fDiscogsToken->Hide();
		fDiscogsPage->Hide();
	}
	fDiscogsToken->SetModificationMessage(new BMessage(kMsgDiscogsToken));
	fDiscogsToken->SetToolTip(B_TRANSLATE("Discogs only answers with a personal token (kept hidden here). At "
		"discogs.com, open Settings > Developers and choose Generate new token."));
	static const int32 kSources[] = { 0, 1, 2, 3 };
	static const char* kSourceLabels[] = { "MusicBrainz", "iTunes", "Deezer", "Discogs" };
	fCoverPreferred = _EdgeField("preferred cover", B_TRANSLATE("Preferred source:"),
		kSources, kSourceLabels, 4);
	fLosslessCover = _EdgeField("lossless cover", B_TRANSLATE("Lossless files:"), kEdges,
		kEdgeLabels, 5);
	fLosslessCover->SetToolTip(B_TRANSLATE("Largest size of the cover stored inside each "
		"lossless file. 1200 px looks sharp; the original suits an archive."));
	fMP3Cover = _EdgeField("mp3 cover", B_TRANSLATE("Lossy files:"), kEdges, kEdgeLabels, 5);
	fMP3Cover->SetToolTip(B_TRANSLATE("Largest size of the cover stored inside each lossy "
		"file. 600 px keeps files small and suits older players."));
	fCoverQuality = _EdgeField("cover quality", B_TRANSLATE("JPEG quality:"), kQualities,
		kQualityLabels, 4);
	fCoverQuality->SetToolTip(B_TRANSLATE("For covers that have to be converted or shrunk. "
		"A cover that already fits is stored untouched."));
	fCoverLimit = _EdgeField("cover max kb", B_TRANSLATE("Largest lossy cover file:"), kLimits,
		kLimitLabels, 7);
	fCoverLimit->SetToolTip(B_TRANSLATE("A cover for lossy files over this is saved again at "
		"a lower quality, then smaller, until it fits. Lossless files aren't limited by it."));
	fSaveCover = Toggle("save cover", B_TRANSLATE("Also save the original cover in the album "
		"folder"));
	fCoverName = new BTextControl("cover name", B_TRANSLATE("File name:"), "", NULL);
	fCoverName->SetModificationMessage(new BMessage(kMsgCoverName));
	fCoverName->SetToolTip(B_TRANSLATE("Such as cover, folder or Front. The file type is "
		"added."));

	BView* page = new BView(B_TRANSLATE("Artwork"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Heading(B_TRANSLATE("Where covers come from")))
		.Add(fCoverCAA)
		.Add(fCoverITunes)
		.Add(fCoverDeezer)
		.Add(fCoverDiscogs)
		.Add(fCoverFolder)
		.AddGroup(B_HORIZONTAL)
			.Add(fCoverPreferred)
			.AddGlue()
		.End()
		.Add(Note(B_TRANSLATE("Artist and album names are sent to iTunes, Deezer and Discogs.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(Heading(B_TRANSLATE("Stored inside each file (never enlarged)")))
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
			.AddMenuField(fLosslessCover, 0, 0, B_ALIGN_RIGHT)
			.Add(new BStringView(NULL, B_TRANSLATE("(FLAC: 16 MB max)")), 2, 0)
			.AddMenuField(fMP3Cover, 0, 1, B_ALIGN_RIGHT)
			.Add(new BStringView(NULL, B_TRANSLATE("(Ogg Vorbis, Opus: 11 MB max)")), 2, 1)
			.AddMenuField(fCoverQuality, 0, 2, B_ALIGN_RIGHT)
			.AddMenuField(fCoverLimit, 0, 3, B_ALIGN_RIGHT)
			.Add(new BStringView(NULL, B_TRANSLATE("(lossy files only)")), 2, 3)
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Saved beside the music")))
		.Add(fSaveCover)
		.Add(fCoverName)
		.AddGlue()
		.Add(_RestoreButtons(3));
	return page;
}


BView*
PreferencesWindow::_LookupPage()
{
	BPopUpMenu* menu = new BPopUpMenu("preferred");
	for (int32 position = 0; position < SOURCE_COUNT; position++) {
		menu->AddItem(new BMenuItem(SourceName(kSourceOrder[position]),
			new BMessage(kMsgLookupChanged)));
	}
	menu->ItemAt(SourceMenuPosition(SOURCE_MUSICBRAINZ))->SetMarked(true);
	fPreferred = new BMenuField("preferred", B_TRANSLATE("Preferred source:"), menu);

	fUseMusicBrainz = new BCheckBox("use musicbrainz", B_TRANSLATE("Use MusicBrainz"),
		new BMessage(kMsgLookupChanged));
	fUseCDText = new BCheckBox("use cdtext", B_TRANSLATE("Use CD-Text"),
		new BMessage(kMsgLookupChanged));
	fUseHaiku = new BCheckBox("use haiku", B_TRANSLATE("Use Haiku's own lookup"),
		new BMessage(kMsgLookupChanged));
	fUseGnudb = new BCheckBox("use gnudb", B_TRANSLATE("Use gnudb"),
		new BMessage(kMsgLookupChanged));
	fEmail = new BTextControl("email", B_TRANSLATE("Your email:"), "",
		new BMessage(kMsgLookupChanged));
	fEmail->SetModificationMessage(new BMessage(kMsgEmailTyped));
	fEmail->SetExplicitMinSize(BSize(be_plain_font->Size() * 28, B_SIZE_UNSET));
	// ends where the Discogs button does
	fEmail->SetExplicitMaxSize(BSize(TokenControlWidth() + be_control_look->DefaultItemSpacing()
		+ fDiscogsPage->PreferredSize().width, B_SIZE_UNSET));
	fGnudbState = new BStringView("gnudb state", "");

	fAccurateRip = new BCheckBox("accuraterip",
		B_TRANSLATE("Check rips against AccurateRip"), new BMessage(kMsgPrefsAccurateRip));
	fAccurateRip->SetTarget(fOwner);
	fCTDB = new BCheckBox("ctdb", B_TRANSLATE("Also check against the CUETools Database (CTDB)"),
		new BMessage(kMsgPrefsCTDB));
	fCTDB->SetTarget(fOwner);
	fCTDBRepair = new BCheckBox("ctdb repair",
		B_TRANSLATE("Repair damaged tracks using the database's recovery data"),
		new BMessage(kMsgPrefsCTDBRepair));
	fCTDBRepair->SetTarget(fOwner);
	fRecheck = new BCheckBox("recheck unverified",
		B_TRANSLATE("Look again at tracks that didn't verify, once a week"),
		new BMessage(kMsgPrefsRecheck));
	fRecheck->SetTarget(fOwner);
	fRecheck->SetToolTip(B_TRANSLATE("The databases grow. CD Masher keeps a small record of "
		"each track that didn't match, and asks again at launch whether it matches now. Only "
		"the disc's table of contents is sent."));
	fCTDBRepair->SetToolTip(B_TRANSLATE("When a track doesn't verify, CD Masher fetches the "
		"recovery data for the disc and corrects damage of up to about 40 sectors in a row, "
		"then checks the result against the database. Needs every track ripped in one go."));

	WrappedText* sourcesNote = Note(B_TRANSLATE("Disc details come from these sources. More in "
		"the user guide."));
	GuideLink(sourcesNote, B_TRANSLATE("user guide"), "Disc details", this);
	WrappedText* discogsNote = Note(DiscogsHasOwnKey() ? B_TRANSLATE("Covers are chosen "
		"under Artwork.") : B_TRANSLATE("Needs a token from your Discogs account. How to get one."));
	if (!DiscogsHasOwnKey())
		GuideLink(discogsNote, B_TRANSLATE("How to get one"), "Disc details", this);

	BView* page = new BView(B_TRANSLATE("Lookup"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(sourcesNote)
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fPreferred)
			.AddGlue()
		.End()
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(fUseMusicBrainz)
		.Add(fDiscogsInfo)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(be_plain_font->Size() * 2, 0, 0, 0)
			.Add(discogsNote)
			.AddStrut(B_USE_SMALL_SPACING)
			.AddGroup(B_HORIZONTAL)
				.Add(fDiscogsToken)
				.Add(fDiscogsPage)
				.AddGlue()
			.End()
		.End()
		.Add(fUseGnudb)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(be_plain_font->Size() * 2, 0, 0, 0)
			.Add(Note(B_TRANSLATE("gnudb needs your email address.")))
			.AddStrut(B_USE_SMALL_SPACING)
			.Add(fEmail)
			.Add(fGnudbState)
		.End()
		.Add(fUseHaiku)
		.Add(fUseCDText)
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(fUpdates)
		.AddGlue()
		.Add(_RestoreButtons(4));
	return page;
}


BView*
PreferencesWindow::_VerificationPage()
{
	BView* page = new BView(B_TRANSLATE("Verification"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("After each rip, CD Masher can compare every track with "
			"checksums of the same disc ripped by other people. A track that matches is "
			"known to be accurate, and careful reading is only suggested for tracks "
			"that don't.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("AccurateRip")))
		.Add(Note(B_TRANSLATE("AccurateRip's database holds checksums of tracks other people "
			"ripped. After each rip, CD Masher compares yours with them, so a track that "
			"matches is known to be accurate, and careful reading is only suggested for "
			"tracks that don't. Only the disc's ID numbers are sent, and nothing is "
			"submitted.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(fAccurateRip)
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("CUETools Database")))
		.Add(Note(B_TRANSLATE("CTDB is a second database of rips, built by people using "
			"CUETools. A track that matches it counts as accurate too. Only the disc's "
			"table of contents is sent, and nothing is submitted. Repairing downloads the "
			"disc's recovery file, about 190 KB.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(fCTDB)
		.Add(fCTDBRepair)
		.Add(fRecheck)
		.AddGlue()
		.Add(_RestoreButtons(5));
	return page;
}


BView*
PreferencesWindow::_GenresPage()
{
	fGenreList = Toggle("use genre list", B_TRANSLATE("Use this list: lookup genres are condensed to the genres below"));
	BView* page = new BView(B_TRANSLATE("Genres"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_SPACING)
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(fGenreList)
		.Add(new GenreEditor(BMessenger(), 0))
		.Add(_RestoreButtons(7));
	return page;
}


void
PreferencesWindow::_SendLookup(bool askNow)
{
	BMenuItem* marked = fPreferred->Menu()->FindMarked();
	int32 preferred = marked != NULL ? kSourceOrder[fPreferred->Menu()->IndexOf(marked)]
		: SOURCE_MUSICBRAINZ;
	bool use = fUseGnudb->Value() == B_CONTROL_ON;
	BString email(fEmail->Text());
	email.Trim();

	const char* state = "";
	if (use && !ValidEmail(email))
		state = B_TRANSLATE("Enter your full email address. Until then gnudb isn't used.");
	fGnudbState->SetText(state);

	// text controls also report changes that change nothing
	BString combined;
	const bool musicBrainz = fUseMusicBrainz->Value() == B_CONTROL_ON;
	const bool cdText = fUseCDText->Value() == B_CONTROL_ON;
	const bool haiku = fUseHaiku->Value() == B_CONTROL_ON;
	combined << preferred << use << email << musicBrainz << cdText << haiku;
	// finishing an address that typing already saved still counts
	if (combined == fSentLookup && !askNow)
		return;
	fSentLookup = combined;
	BMessage message(kMsgPrefsLookup);
	message.AddInt32("preferred", preferred);
	message.AddBool("gnudb", use);
	message.AddBool("musicbrainz", musicBrainz);
	message.AddBool("cdtext", cdText);
	message.AddBool("haiku", haiku);
	message.AddString("email", email);
	message.AddBool("ask now", askNow);
	fOwner.SendMessage(&message);
}


void
PreferencesWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgPrefsShow:
		{
			if (IsHidden())
				Show();
			int32 tab;
			if (message->FindInt32("tab", &tab) == B_OK && fTabs != NULL
					&& tab >= 0 && tab < fTabs->CountTabs())
				fTabs->Select(tab);
			BString device;
			if (message->FindString("device", &device) == B_OK && fDrivePage != NULL)
				fDrivePage->SelectDevice(device);
			Activate();
			break;
		}

		// a choice made, or an address finished
		case kMsgLookupChanged:
			_SendLookup(true);
			break;

		case kMsgEmailTyped:
			_SendLookup(false);
			break;

		case kMsgPrefsUpdate:
			_Update(message);
			break;

		case kMsgToggle:
		{
			// a checkbox or the ID3 menu, forwarded as a setting
			BString key = message->GetString("key", "");
			BMessage set(kMsgPrefsSet);
			if (key != "id3v1")
				set.AddBool(key, message->GetInt32("be:value", 0) != 0);
			else {
				BMenuItem* marked = fID3->Menu()->FindMarked();
				set.AddBool(key, marked != NULL && fID3->Menu()->IndexOf(marked) == 1);
			}
			fOwner.SendMessage(&set);
			break;
		}

		case kMsgEdge:
		{
			BMessage set(kMsgPrefsSet);
			set.AddInt32(message->GetString("key", ""), message->GetInt32("edge", 0));
			fOwner.SendMessage(&set);
			break;
		}

		case kMsgGuideSection:
			fOwner.SendMessage(message);
			break;

		case kMsgDiscogsPage:
		{
			BUrl url;
			url.SetUrlString(BString("https://www.discogs.com/settings/developers"), true);
			url.OpenWithPreferredApplication();
			break;
		}

		case kMsgDiscogsToken:
		{
			BMessage set(kMsgPrefsSet);
			set.AddString("discogs token", fDiscogsToken->Text());
			fOwner.SendMessage(&set);
			break;
		}

		case kMsgCoverName:
		{
			BMessage set(kMsgPrefsSet);
			set.AddString("cover name", fCoverName->Text());
			fOwner.SendMessage(&set);
			break;
		}

		case kMsgRevert:
		case kMsgDefaults:
			_Restore(message->GetInt32("tab", 0), message->what == kMsgDefaults);
			break;

		default:
			BWindow::MessageReceived(message);
	}
}


void
PreferencesWindow::_Update(BMessage* message)
{
	for (int32 i = 0; i < FORMAT_COUNT; i++) {
		BString folder = message->GetString("folder", i, "");
		fFolders[i]->SetText(folder.IsEmpty() ? B_TRANSLATE("Not set") : folder.String());
		fFolders[i]->SetToolTip(B_TRANSLATE("Drop a folder here, or use Folder" B_UTF8_ELLIPSIS));
	}

	// filled once; afterwards these controls are the ones that change them
	if (fSentLookup.IsEmpty()) {
		int32 preferred = message->GetInt32("preferred", SOURCE_MUSICBRAINZ);
		BMenuItem* item = fPreferred->Menu()->ItemAt(SourceMenuPosition(preferred));
		if (item != NULL)
			item->SetMarked(true);
		bool use = message->GetBool("gnudb", false);
		BString email = message->GetString("email", "");
		fUseGnudb->SetValue(use);
		const bool musicBrainz = message->GetBool("musicbrainz", true);
		const bool cdText = message->GetBool("cdtext", true);
		const bool haiku = message->GetBool("haiku", true);
		fUseMusicBrainz->SetValue(musicBrainz);
		fUseCDText->SetValue(cdText);
		fUseHaiku->SetValue(haiku);
		fSentLookup << (item != NULL ? preferred : 0) << use << email << musicBrainz << cdText
			<< haiku;
		fEmail->SetText(email);
	}

	BString source = message->GetString("layout source", "");
	BString layout;
	if (source.IsEmpty())
		layout = B_TRANSLATE("No folder chosen yet.");
	else
		layout << source;
	fLayout->SetText(layout);
	fLayout->SetToolTip(layout.String());
	fApplyLayout->SetEnabled(!source.IsEmpty());
	fApplyLayout->SetValue(!source.IsEmpty() && message->GetBool("apply layout", true));
	fCueSheet->SetValue(message->GetBool("cue sheet", false));
	fNames->Update(message);
	fAutoRipBox->SetValue(message->GetBool("autorip", false));
	{
		bool several = message->GetInt32("drive count", 1) > 1;
		fAutoRipBox->SetEnabled(!several);
		if (several && fAutoRipNote->IsHidden())
			fAutoRipNote->Show();
		else if (!several && !fAutoRipNote->IsHidden())
			fAutoRipNote->Hide();
	}
	fCarefulBox->SetValue(message->GetBool("careful", false));
	fEjectBox->SetValue(message->GetBool("eject", true));
	fImageBox->SetValue(message->GetBool("image", false));
	fSaveCover->SetValue(message->GetBool("save cover", false));
	fID3->Menu()->ItemAt(message->GetBool("id3v1", false) ? 1 : 0)->SetMarked(true);
	Mark(fLosslessCover, message->GetInt32("lossless cover", 1200));
	Mark(fMP3Cover, message->GetInt32("mp3 cover", 600));
	Mark(fCoverQuality, message->GetInt32("cover quality", 95));
	Mark(fCoverLimit, message->GetInt32("cover max kb", 0));
	Mark(fCoverPreferred, message->GetInt32("preferred cover", 0));
	fDiscogsInfo->SetValue(message->GetBool("use discogs info", true));
	fGenreList->SetValue(message->GetBool("use genre list", false));
	fUpdates->SetValue(message->GetBool("check updates", true));
	fCoverCAA->SetValue(message->GetBool("use caa", true));
	fCoverITunes->SetValue(message->GetBool("use itunes", true));
	fCoverDeezer->SetValue(message->GetBool("use deezer", true));
	fCoverDiscogs->SetValue(message->GetBool("use discogs", true));
	fCoverFolder->SetValue(message->GetBool("use folder cover", true));
	if (!fDiscogsToken->TextView()->IsFocus()
			&& strcmp(fDiscogsToken->Text(), message->GetString("discogs token", "")) != 0)
		fDiscogsToken->SetText(message->GetString("discogs token", ""));
	// setting the same text would report a change, and the two windows would answer
	// each other forever
	if (!fCoverName->TextView()->IsFocus()
			&& strcmp(fCoverName->Text(), message->GetString("cover name", "cover")) != 0)
		fCoverName->SetText(message->GetString("cover name", "cover"));
	for (BMenuField* field : { fLosslessFormat, fLossyFormat }) {
		int32 format = message->GetInt32(field == fLosslessFormat ? "lossless format"
			: "lossy format", 0);
		for (int32 i = 0; i < field->Menu()->CountItems(); i++) {
			BMenuItem* item = field->Menu()->ItemAt(i);
			int32 value = 0;
			item->Message()->FindInt32("edge", &value);
			if (value == format)
				item->SetMarked(true);
		}
		field->SetEnabled(true);
	}
	fLosslessBox->SetValue(message->GetBool("lossless on", true));
	fLossyBox->SetValue(message->GetBool("lossy on", true));
	{
		BMenu* menu = fQuality->Menu();
		BString labels;
		for (int32 i = 0; message->HasString("quality label", i); i++)
			labels << message->GetString("quality label", i, "") << "\n";
		if (labels != fQualityLabels) {
			fQualityLabels = labels;
			while (menu->CountItems() > 0)
				delete menu->RemoveItem((int32)0);
			for (int32 i = 0; message->HasString("quality label", i); i++) {
				BMessage* choice = new BMessage(kMsgEdge);
				choice->AddString("key", "quality");
				choice->AddInt32("edge", i);
				menu->AddItem(new BMenuItem(message->GetString("quality label", i, ""), choice));
			}
			menu->SetTargetForItems(this);
			float widest = 0;
			for (int32 i = 0; i < menu->CountItems(); i++)
				widest = std::max(widest, be_plain_font->StringWidth(menu->ItemAt(i)->Label()));
			fQuality->SetExplicitMaxSize(BSize(widest + be_plain_font->Size() * 4, B_SIZE_UNSET));
		}
		BMenuItem* item = menu->ItemAt(message->GetInt32("quality", 0));
		if (item != NULL)
			item->SetMarked(true);
		fQuality->SetEnabled(fLossyBox->Value() == B_CONTROL_ON);
	}
	if (!fOpened.HasBool("careful"))
		fOpened = *message;
	fAlbumLog->SetValue(message->GetBool("album log", false));
	fExtraTags->SetValue(message->GetBool("extra tags", true));
	fReplayGain->SetValue(message->GetBool("replay gain", true));
	fBothNames->SetValue(message->GetBool("both names", true));
	fAccurateRip->SetValue(message->GetBool("accuraterip", true));
	fCTDB->SetValue(message->GetBool("ctdb", true));
	fCTDBRepair->SetValue(message->GetBool("ctdb repair", true));
	fRecheck->SetValue(message->GetBool("recheck unverified", true));

	fDrivePage->SetCareful(message->GetBool("careful", false));
}


void
PreferencesWindow::WindowActivated(bool active)
{
	if (!active)
		fDrivePage->Commit();
}


bool
PreferencesWindow::QuitRequested()
{
	fDrivePage->Commit();
	// closing only hides it, so the next opening is instant; when the app is quitting it
	// is the application's thread that asks, and then the window really goes
	if (find_thread(NULL) != Thread()) {
		return true;
	}
	Hide();
	return false;
}


// Defaults or Revert for one tab. Defaults leaves what's personal alone: folders,
// email, drive offsets and the Tracker layout.
void
PreferencesWindow::_Restore(int32 tab, bool defaults)
{
	BMessage set(kMsgPrefsSet);
	const BMessage& from = fOpened;
	auto flag = [&](const char* key, bool standard) {
		set.AddBool(key, defaults ? standard : from.GetBool(key, standard));
	};
	auto edge = [&](const char* key, int32 standard) {
		set.AddInt32(key, defaults ? standard : from.GetInt32(key, standard));
	};
	switch (tab) {
		case 0:
			flag("lossless on", true);
			flag("lossy on", true);
			edge("lossless format", FORMAT_ALAC);
			edge("lossy format", FORMAT_MP3);
			edge("quality", 0);
			flag("autorip", false);
			flag("careful", false);
			flag("eject", true);
			flag("image", false);
			flag("id3v1", false);
			flag("extra tags", true);
			flag("replay gain", true);
			flag("both names", true);
			flag("cue sheet", false);
			flag("album log", false);
			break;
		case 1:
			fOwner.SendMessage(kMsgPrefsClear);
			return;
		case 3:
			edge("lossless cover", 1200);
			edge("mp3 cover", 600);
			edge("cover quality", 95);
			edge("cover max kb", 0);
			edge("preferred cover", 0);
			flag("use caa", true);
			flag("use itunes", true);
			flag("use deezer", true);
			flag("use discogs", true);
			flag("use discogs info", true);
			flag("use folder cover", true);
			flag("save cover", false);
			set.AddString("cover name", defaults ? "cover" : from.GetString("cover name", "cover"));
			break;
		case 4:
		{
			// the lookup controls hold their own state
			fPreferred->Menu()->ItemAt(SourceMenuPosition(defaults ? SOURCE_MUSICBRAINZ
				: from.GetInt32("preferred", SOURCE_MUSICBRAINZ)))->SetMarked(true);
			fUseMusicBrainz->SetValue(defaults || from.GetBool("musicbrainz", true));
			fUseCDText->SetValue(defaults || from.GetBool("cdtext", true));
			fUseHaiku->SetValue(defaults || from.GetBool("haiku", true));
			fUseGnudb->SetValue(!defaults && from.GetBool("gnudb", false));
			fUpdates->SetValue(defaults || from.GetBool("check updates", true));
			{
				BMessage updates(kMsgPrefsSet);
				updates.AddBool("check updates", fUpdates->Value() != 0);
				fOwner.SendMessage(&updates);
			}
			if (!defaults)
				fEmail->SetText(from.GetString("email", ""));
			_SendLookup(true);
			return;
		}
		case 7:
			flag("use genre list", false);
			fGenreList->SetValue(!defaults && from.GetBool("use genre list", false));
			break;
		case 5:
			flag("accuraterip", true);
			flag("ctdb", true);
			flag("ctdb repair", true);
			flag("recheck unverified", true);
			break;
	}
	fOwner.SendMessage(&set);
}
