#include "PreferencesWindow.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <MenuField.h>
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

#include "CalibrationWindow.h"
#include "DriveInfo.h"
#include "Indexes.h"
#include "Process.h"
#include "Setup.h"
#include "Sources.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PreferencesWindow"


enum {
	kMsgInstall = 'suIn',
	kMsgInstalled = 'suId',
	kMsgLookupChanged = 'prLc',
	kMsgEmailTyped = 'prEt'
};


struct InstallRequest {
	std::vector<BString>	arguments;
	BMessenger				target;
};


static int32
InstallThread(void* data)
{
	InstallRequest* request = static_cast<InstallRequest*>(data);
	BString errors;
	BString output;
	status_t status = RunProcess(request->arguments, [&](const void* bytes, size_t size) {
		output.Append((const char*)bytes, size);
		if (output.Length() > 2048)
			output.Remove(0, output.Length() - 2048);
	}, &errors, NULL);

	BMessage message(kMsgInstalled);
	message.AddInt32("status", status);
	message.AddString("details", errors.IsEmpty() ? output : errors);
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


static BStringView*
Heading(const char* text)
{
	BStringView* view = new BStringView(NULL, text);
	view->SetFont(be_bold_font);
	return view;
}


// a line of explanation
static BStringView*
Note(const char* text)
{
	return new BStringView(NULL, text);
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


PreferencesWindow::PreferencesWindow(const BMessenger& owner, bool welcome)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("CD Masher preferences"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fOwner(owner),
	fInstaller(-1)
{
	BTabView* tabs = new BTabView("tabs", B_WIDTH_FROM_LABEL);
	tabs->SetBorder(B_NO_BORDER);
	tabs->AddTab(_FoldersPage());
	tabs->AddTab(_DrivePage());
	tabs->AddTab(_LookupPage());
	tabs->AddTab(_LibraryPage());
	tabs->AddTab(_ToolsPage());

	BStringView* greeting = Note(B_TRANSLATE("Welcome to CD Masher. Look through these "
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

	_Refresh();
	// a missing tool matters more than anything else on a first launch
	for (int32 i = 0; welcome && i < kToolCount; i++) {
		if (!IsInstalled(kTools[i].command))
			tabs->Select(4);
	}
	CenterOnScreen();
}


BView*
PreferencesWindow::_FoldersPage()
{
	BGridLayout* grid = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING);
	BView* folders = new BView("folders", 0);
	folders->SetLayout(grid);
	static const Format kOrder[FORMAT_COUNT] = { FORMAT_FLAC, FORMAT_ALAC, FORMAT_MP3,
		FORMAT_AAC, FORMAT_VORBIS, FORMAT_OPUS };
	for (int32 row = 0; row < FORMAT_COUNT; row++) {
		Format format = kOrder[row];
		fFolders[format] = Value(NULL);
		BMessage* message = new BMessage(kMsgPrefsChooseFolder);
		message->AddInt32("format", format);
		BButton* button = new BButton(FormatName(format),
			B_TRANSLATE("Folder" B_UTF8_ELLIPSIS), message);
		button->SetTarget(fOwner);
		grid->AddView(new BStringView(NULL, format == FORMAT_ALAC
			? B_TRANSLATE("Apple Lossless (ALAC)") : FormatName(format)), 0, row);
		grid->AddView(fFolders[format], 1, row);
		grid->AddView(button, 2, row);
	}
	grid->SetColumnWeight(1, 10);

	BView* page = new BView(B_TRANSLATE("Folders"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("Where each format's files are saved. Albums get their own "
			"folders inside.")))
		.Add(Note(B_TRANSLATE("If a folder is missing when you rip, you'll be asked for "
			"one.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(folders)
		.AddGlue();
	return page;
}


BView*
PreferencesWindow::_DrivePage()
{
	fDrive = new BMenuField("drive", B_TRANSLATE("Drive:"), new BPopUpMenu(""));
	// never cut short: where a value came from matters
	fOffset = new BStringView("offset", "");
	BButton* advanced = new BButton("calibration", B_TRANSLATE("Drive Calibration" B_UTF8_ELLIPSIS),
		new BMessage(kMsgPrefsCalibrate));
	advanced->SetTarget(fOwner);
	fDirectRead = new BCheckBox("direct read", B_TRANSLATE("Read directly from the drive"),
		new BMessage(kMsgPrefsDirectRead));
	fDirectRead->SetTarget(fOwner);
	fDirectRead->SetToolTip(B_TRANSLATE("Reads the audio from the drive itself, which is "
		"quicker and reports the pauses and retries that Haiku's CD file system hides.\n"
		"Off reads through the CD file system."));
	fWarmUp = new BCheckBox("warm up", B_TRANSLATE("Warm up the drive before ripping"),
		new BMessage(kMsgPrefsWarmUp));
	fWarmUp->SetTarget(fOwner);
	fWarmUp->SetToolTip(B_TRANSLATE("A drive that has been idle can pause for a moment "
		"as it starts reading.\nThis reads a short stretch from the start of the disc "
		"first, so those pauses come before the rip."));

	BView* page = new BView(B_TRANSLATE("Drive"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("Each CD drive model starts reading audio a little early or "
			"late.")))
		.Add(Note(B_TRANSLATE("The drive offset corrects that, so tracks begin where they "
			"should.")))
		.Add(Note(B_TRANSLATE("It doesn't repair read errors. Each drive needs it only "
			"once.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fDrive)
			.AddGlue()
		.End()
		.Add(fOffset)
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(advanced)
			.AddGlue()
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Note(B_TRANSLATE("Drive Calibration looks the offset up in AccurateRip's public "
			"drive list, only when you ask,")))
		.Add(Note(B_TRANSLATE("and lets you check it or type your own.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(fDirectRead)
		.Add(Note(B_TRANSLATE("Quicker, and shows the pauses and retries that Haiku's CD "
			"file system keeps to itself.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(fWarmUp)
		.Add(Note(B_TRANSLATE("Some drives pause at the start of a disc after sitting idle. "
			"Reading a little first gets those pauses out of the way.")))
		.AddGlue();
	return page;
}


BView*
PreferencesWindow::_LookupPage()
{
	BPopUpMenu* menu = new BPopUpMenu("preferred");
	for (int32 source = 0; source < SOURCE_COUNT; source++)
		menu->AddItem(new BMenuItem(SourceName(source), new BMessage(kMsgLookupChanged)));
	menu->ItemAt(SOURCE_MUSICBRAINZ)->SetMarked(true);
	fPreferred = new BMenuField("preferred", B_TRANSLATE("Preferred source:"), menu);

	fUseGnudb = new BCheckBox("use gnudb", B_TRANSLATE("Use gnudb"),
		new BMessage(kMsgLookupChanged));
	fEmail = new BTextControl("email", B_TRANSLATE("Your email:"), "",
		new BMessage(kMsgLookupChanged));
	fEmail->SetModificationMessage(new BMessage(kMsgEmailTyped));
	fEmail->SetExplicitMinSize(BSize(be_plain_font->Size() * 28, B_SIZE_UNSET));
	fGnudbState = new BStringView("gnudb state", "");

	BView* page = new BView(B_TRANSLATE("Lookup"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("Where disc details come from. The preferred one is shown "
			"first when it has a match;")))
		.Add(Note(B_TRANSLATE("the Source menu in the main window switches between them.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fPreferred)
			.AddGlue()
		.End()
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(Note(B_TRANSLATE("MusicBrainz: releases, covers, composers and original years.")))
		.Add(Note(B_TRANSLATE("gnudb: a large community database of titles.")))
		.Add(Note(B_TRANSLATE("CD-Text: titles stored on some discs. Works offline.")))
		.Add(Note(B_TRANSLATE("Haiku: names from CD-Text, gnudb or an earlier lookup.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("gnudb")))
		.Add(Note(B_TRANSLATE("gnudb asks for its user's email with every lookup. Yours is "
			"sent only to gnudb,")))
		.Add(Note(B_TRANSLATE("and only while this is checked.")))
		.Add(Note(B_TRANSLATE("This doesn't change Haiku's own lookup when a disc mounts.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(fUseGnudb)
		.Add(fEmail)
		.Add(fGnudbState)
		.AddGlue();
	return page;
}


void
PreferencesWindow::_SendLookup(bool askNow)
{
	BMenuItem* marked = fPreferred->Menu()->FindMarked();
	int32 preferred = marked != NULL ? fPreferred->Menu()->IndexOf(marked) : 0;
	bool use = fUseGnudb->Value() == B_CONTROL_ON;
	BString email(fEmail->Text());
	email.Trim();

	const char* state = "";
	if (use && !ValidEmail(email))
		state = B_TRANSLATE("Enter your full email address. Until then gnudb isn't used.");
	fGnudbState->SetText(state);

	// text controls also report changes that change nothing
	BString combined;
	combined << preferred << use << email;
	// finishing an address that typing already saved still counts
	if (combined == fSentLookup && !askNow)
		return;
	fSentLookup = combined;
	BMessage message(kMsgPrefsLookup);
	message.AddInt32("preferred", preferred);
	message.AddBool("gnudb", use);
	message.AddString("email", email);
	message.AddBool("ask now", askNow);
	fOwner.SendMessage(&message);
}


BView*
PreferencesWindow::_LibraryPage()
{
	fIndexes = new BStringView("index summary", "");
	fAttributes = new BStringView("attribute summary", "");
	BButton* indexes = new BButton("indexes",
		B_TRANSLATE("Indexes and attributes" B_UTF8_ELLIPSIS),
		new BMessage(kMsgPrefsIndexes));
	indexes->SetTarget(fOwner);

	fLayout = Value("layout");
	BButton* model = new BButton("model", B_TRANSLATE("Copy layout" B_UTF8_ELLIPSIS),
		new BMessage(kMsgPrefsChooseModel));
	model->SetTarget(fOwner);
	fApplyLayout = new BCheckBox("apply layout",
		B_TRANSLATE("Use this layout for new album folders"),
		new BMessage(kMsgPrefsApplyNew));
	fApplyLayout->SetTarget(fOwner);

	BView* page = new BView(B_TRANSLATE("Library"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, 0)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Heading(B_TRANSLATE("Searching")))
		.Add(Note(B_TRANSLATE("Indexes let Haiku find your music by artist, album and "
			"more.")))
		.Add(Note(B_TRANSLATE("Attributes let Tracker show those details as columns.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(fIndexes)
		.Add(fAttributes)
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(indexes)
			.AddGlue()
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Tracker layout")))
		.Add(Note(B_TRANSLATE("Arrange an album folder in Tracker, close its window, then "
			"copy its layout.")))
		.Add(Note(B_TRANSLATE("Only folders that hold audio files get it.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fLayout, 10)
			.Add(model)
		.End()
		.Add(fApplyLayout)
		.AddGlue();
	return page;
}


BView*
PreferencesWindow::_ToolsPage()
{
	static const char* kUses[] = {
		B_TRANSLATE_MARK("MP3"),
		B_TRANSLATE_MARK("FLAC"),
		B_TRANSLATE_MARK("Other formats, and checking every file"),
		B_TRANSLATE_MARK("Disc details, covers and the drive list")
	};
	BGridLayout* grid = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING);
	BView* tools = new BView("tools", 0);
	tools->SetLayout(grid);
	for (int32 i = 0; i < kToolCount; i++) {
		fTools[i] = new BStringView(NULL, "");
		grid->AddView(new BStringView(NULL, kTools[i].command), 0, i);
		grid->AddView(new BStringView(NULL, B_TRANSLATE_NOCOLLECT(kUses[i])), 1, i);
		grid->AddView(fTools[i], 2, i);
	}
	grid->SetColumnWeight(1, 10);
	fInstall = new BButton("install", B_TRANSLATE("Install missing tools" B_UTF8_ELLIPSIS),
		new BMessage(kMsgInstall));

	BView* page = new BView(B_TRANSLATE("Tools"), 0);
	BLayoutBuilder::Group<>(page, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(Note(B_TRANSLATE("CD Masher uses these programs. They install from Haiku's "
			"package system.")))
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(tools)
		.AddGroup(B_HORIZONTAL)
			.Add(fInstall)
			.AddGlue()
		.End()
		.AddGlue();
	return page;
}


void
PreferencesWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgPrefsShow:
			Activate();
			break;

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

		case kMsgInstall:
			_Install();
			break;

		case kMsgInstalled:
		{
			fInstaller = -1;
			_Refresh();
			if (message->GetInt32("status", B_ERROR) != B_OK) {
				BString text(B_TRANSLATE("The tools couldn't be installed."));
				text << "\n\n" << message->GetString("details", "");
				(new BAlert("install", text, B_TRANSLATE("OK"), NULL, NULL,
					B_WIDTH_AS_USUAL, B_WARNING_ALERT))->Go(NULL);
			}
			break;
		}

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
		fFolders[i]->SetToolTip(folder.String());
	}

	// filled once; afterwards these controls are the ones that change them
	if (fSentLookup.IsEmpty()) {
		int32 preferred = message->GetInt32("preferred", SOURCE_MUSICBRAINZ);
		BMenuItem* item = fPreferred->Menu()->ItemAt(preferred);
		if (item != NULL)
			item->SetMarked(true);
		bool use = message->GetBool("gnudb", false);
		BString email = message->GetString("email", "");
		fUseGnudb->SetValue(use);
		fSentLookup << (item != NULL ? preferred : 0) << use << email;
		fEmail->SetText(email);
	}

	BString source = message->GetString("layout source", "");
	BString layout;
	if (source.IsEmpty())
		layout = B_TRANSLATE("No layout chosen yet.");
	else
		layout << B_TRANSLATE("Copied from: ") << source;
	fLayout->SetText(layout);
	fLayout->SetToolTip(layout.String());
	fApplyLayout->SetEnabled(!source.IsEmpty());
	fApplyLayout->SetValue(!source.IsEmpty() && message->GetBool("apply layout", true));
	fWarmUp->SetValue(message->GetBool("warm up", false));
	fDirectRead->SetValue(message->GetBool("direct read", true));

	BString drive = message->GetString("drive", "");
	fSelectedDrive = drive;
	BMenu* drives = fDrive->Menu();
	drives->RemoveItems(0, drives->CountItems(), true);
	BString name;
	for (int32 i = 0; message->FindString("drives", i, &name) == B_OK; i++) {
		BMessage* chosen = new BMessage(kMsgPrefsDrive);
		chosen->AddString("drive", name);
		BMenuItem* item = new BMenuItem(name, chosen);
		item->SetMarked(name == drive);
		drives->AddItem(item);
	}
	if (drives->CountItems() == 0) {
		drives->AddItem(new BMenuItem(B_TRANSLATE("No CD drive found"), NULL));
		fDrive->SetEnabled(false);
	} else {
		drives->SetTargetForItems(fOwner);
		fDrive->SetEnabled(true);
	}
	fWarmUp->SetEnabled(!drive.IsEmpty());
	fDirectRead->SetEnabled(!drive.IsEmpty());
	BString state;
	int32 offset;
	if (message->FindInt32("offset", &offset) == B_OK) {
		BString from = message->GetString("offset source", "");
		state.SetToFormat(B_TRANSLATE("Saved: %+d samples, %s."), (int)offset,
			from.IsEmpty() ? B_TRANSLATE("entered by you") : from.String());
	} else if (!drive.IsEmpty())
		state = B_TRANSLATE("No offset saved yet. Drive Calibration can look it up.");
	fOffset->SetText(state);
	fOffset->SetToolTip(state.String());
}


void
PreferencesWindow::WindowActivated(bool active)
{
	// indexes may have changed in another window
	if (active)
		_Refresh();
}


bool
PreferencesWindow::QuitRequested()
{
	if (fInstaller >= 0) {
		(new BAlert("install", B_TRANSLATE("Please wait for the installation to finish."),
			B_TRANSLATE("OK")))->Go(NULL);
		return false;
	}
	return true;
}


void
PreferencesWindow::_Refresh()
{
	bool missing = false;
	for (int32 i = 0; i < kToolCount; i++) {
		bool installed = IsInstalled(kTools[i].command);
		missing = missing || !installed;
		fTools[i]->SetText(installed ? B_TRANSLATE("Installed") : B_TRANSLATE("Missing"));
	}
	if (fInstaller >= 0)
		fInstall->SetLabel(B_TRANSLATE("Installing" B_UTF8_ELLIPSIS));
	else
		fInstall->SetLabel(B_TRANSLATE("Install missing tools" B_UTF8_ELLIPSIS));
	fInstall->SetEnabled(missing && fInstaller < 0);

	BVolumeRoster roster;
	BVolume volume;
	int32 drives = 0;
	int32 lacking = 0;
	while (roster.GetNextVolume(&volume) == B_OK) {
		if (!volume.IsPersistent() || !VolumeSupportsQueries(volume.Device()))
			continue;
		drives++;
		if (!MissingStandardIndexes(volume.Device()).empty())
			lacking++;
	}
	BString summary;
	if (lacking == 0)
		summary = B_TRANSLATE("Your drives have the standard music indexes.");
	else {
		summary.SetToFormat(B_TRANSLATE("Drives missing music indexes: %d of %d."),
			(int)lacking, (int)drives);
	}
	fIndexes->SetText(summary);

	AttributeStatus attributes;
	if (CheckAttributes(attributes) != B_OK)
		fAttributes->SetText(B_TRANSLATE("Couldn't read Haiku's audio file type."));
	else if (attributes.missing + attributes.different == 0)
		fAttributes->SetText(B_TRANSLATE("Tracker offers CD Masher's columns."));
	else {
		BString text;
		text.SetToFormat(B_TRANSLATE("Attributes to add or update: %d."),
			(int)(attributes.missing + attributes.different));
		fAttributes->SetText(text);
	}
}


void
PreferencesWindow::_Install()
{
	std::vector<BString> arguments = { "pkgman", "install", "-y" };
	BString names;
	for (int32 i = 0; i < kToolCount; i++) {
		if (!IsInstalled(kTools[i].command)) {
			arguments.push_back(kTools[i].package);
			names << "\n    " << kTools[i].package;
		}
	}
	if (names.IsEmpty() || fInstaller >= 0)
		return;

	BString text(B_TRANSLATE("Install these packages, and anything they need?"));
	text << names;
	BAlert* alert = new BAlert("install", text, B_TRANSLATE("Cancel"), B_TRANSLATE("Install"));
	alert->SetShortcut(0, B_ESCAPE);
	if (alert->Go() != 1)
		return;

	InstallRequest* request = new InstallRequest{ arguments, BMessenger(this) };
	fInstaller = spawn_thread(InstallThread, "install tools", B_NORMAL_PRIORITY, request);
	resume_thread(fInstaller);
	_Refresh();
}
