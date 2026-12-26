#include "SetupWindow.h"

#include <Alert.h>
#include <Button.h>
#include <GroupView.h>
#include <Font.h>
#include <Catalog.h>
#include <GridLayout.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <Volume.h>
#include <VolumeRoster.h>

#include <algorithm>
#include <vector>

#include "DriveOffsets.h"
#include "Indexes.h"
#include "Ripper.h"
#include "Process.h"
#include "Settings.h"
#include "Setup.h"
#include "WrappedText.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SetupWindow"


enum {
	kMsgInstall = 'suIn',
	kMsgInstalled = 'suId',
	kMsgAddAttributes = 'suAt',
	kMsgAddIndexes = 'suIx',
	kMsgApplyAll = 'suAl',
	kMsgLookedUp = 'suLu',
	kMsgDriveOffset = 'drOf',
	// handled by the main window, which owns Preferences and the Library window
	kMsgOpenPreferences = 'stPf',
	kMsgOneFolder = 'stOf',
	kMsgOpenLibrary = 'lbry'
};


static bool
Confirm(const BString& text, const char* action)
{
	BAlert* alert = new BAlert("setup", text, B_TRANSLATE("Cancel"), action);
	alert->SetShortcut(0, B_ESCAPE);
	return alert->Go() == 1;
}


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


SetupWindow::SetupWindow(const BMessenger& owner)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("CD Masher setup assistant"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fOwner(owner),
	fLookingUp(false),
	fInstaller(-1)
{
	BMessenger target = owner;
	auto customize = [&target](const char* label, uint32 what, int32 tab = -1) {
		BMessage* message = new BMessage(what);
		if (tab >= 0)
			message->AddInt32("tab", tab);
		BButton* result = new BButton(NULL, label, message);
		result->SetTarget(target);
		return result;
	};
	auto title = [](const char* text) {
		BStringView* view = new BStringView(NULL, text);
		view->SetFont(be_bold_font);
		return view;
	};

	fInstall = new BButton("install", B_TRANSLATE("Install" B_UTF8_ELLIPSIS),
		new BMessage(kMsgInstall));
	fAttributes = new BButton("attributes", B_TRANSLATE("Add" B_UTF8_ELLIPSIS),
		new BMessage(kMsgAddAttributes));
	fIndexes = new BButton("indexes", B_TRANSLATE("Add" B_UTF8_ELLIPSIS),
		new BMessage(kMsgAddIndexes));
	fAllNote = new BStringView(NULL, "");
	fAll = new BButton("all", B_TRANSLATE("Apply all recommended" B_UTF8_ELLIPSIS),
		new BMessage(kMsgApplyAll));
	for (int32 i = 0; i < 7; i++) {
		fState[i] = new BStringView(NULL, "");
		fRecommended[i] = new WrappedText("");
	}

	BGridLayout* grid = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_DEFAULT_SPACING);
	BView* rows = new BView("rows", 0);
	rows->SetLayout(grid);
	// the state, what the row is about and what is recommended, then the two ways to act
	auto row = [&](int32 index, const char* name, const char* why, BButton* apply,
			BButton* choose) {
		BGroupView* text = new BGroupView(B_VERTICAL, 0);
		BLayoutBuilder::Group<>(text)
			.Add(title(name))
			.Add(new WrappedText(why))
			.Add(fRecommended[index]);
		BGroupView* buttons = new BGroupView(B_VERTICAL, B_USE_SMALL_SPACING);
		// both slots always take room, so the buttons line up from row to row
		buttons->GetLayout()->AddView(apply != NULL ? (BView*)apply : new BView("", 0));
		buttons->GetLayout()->AddView(choose != NULL ? (BView*)choose : new BView("", 0));
		grid->AddView(fState[index], 0, index);
		grid->AddView(text, 1, index);
		grid->AddView(buttons, 2, index);
	};
	row(0, B_TRANSLATE("Tools"), B_TRANSLATE("Small programs that turn the disc's audio into "
		"FLAC, MP3 and the other formats, and check the result. Without them those formats "
		"can't be made."), fInstall, NULL);
	row(1, B_TRANSLATE("Folders"), B_TRANSLATE("Where your music is saved. The quickest way is "
		"one folder for everything; choose each format's own folder in Preferences if you "
		"keep them apart."),
		customize(B_TRANSLATE("One folder" B_UTF8_ELLIPSIS), kMsgOneFolder),
		customize(B_TRANSLATE("Each format" B_UTF8_ELLIPSIS), kMsgOpenPreferences, 1));
	row(2, B_TRANSLATE("Attributes"), B_TRANSLATE("Haiku can keep facts about each file "
		"(artist, album, how it was ripped) next to it, so Tracker can show them as columns. "
		"This tells Tracker which ones exist."), fAttributes,
		customize(B_TRANSLATE("Customize" B_UTF8_ELLIPSIS), kMsgOpenLibrary));
	row(3, B_TRANSLATE("Indexes"), B_TRANSLATE("An index lets Find and saved queries search "
		"those facts instantly instead of reading every file. Needed once per disk that holds "
		"music."), fIndexes,
		customize(B_TRANSLATE("Customize" B_UTF8_ELLIPSIS), kMsgOpenLibrary));
	row(4, B_TRANSLATE("Verification"), B_TRANSLATE("Checks tracks against other people's rips and repairs damaged ones."), NULL,
		customize(B_TRANSLATE("Customize" B_UTF8_ELLIPSIS), kMsgOpenPreferences, 5));
	row(5, B_TRANSLATE("Drive"), B_TRANSLATE("Corrects how early or late your drive reads."),
		NULL,
		customize(B_TRANSLATE("Customize" B_UTF8_ELLIPSIS), kMsgOpenPreferences, 6));
	row(6, B_TRANSLATE("Lookup"), B_TRANSLATE("Where disc details come from."), NULL,
		customize(B_TRANSLATE("Customize" B_UTF8_ELLIPSIS), kMsgOpenPreferences, 4));
	grid->SetColumnWeight(1, 10);
	// wide enough that the text takes few lines, so the list fits a small screen
	grid->SetMinColumnWidth(1, be_plain_font->Size() * 48);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(new WrappedText(B_TRANSLATE("Set these up before your first rip. Each says what's "
			"recommended: apply it here, or open the place to choose for yourself. This list "
			"is always under App > Setup assistant.")))
		.Add(rows)
		.AddGroup(B_HORIZONTAL)
			.Add(fAll)
			.Add(fAllNote)
			.AddGlue()
		.End();
	_Refresh();
	FitWindowToText(this);
	CenterOnScreen();
}


void
SetupWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgInstall:
			_Install();
			break;

		case kMsgAddAttributes:
			_AddAttributes();
			break;

		case kMsgAddIndexes:
			_AddIndexes();
			break;

		case kMsgApplyAll:
			_AddAttributes(true);
			_AddIndexes(true);
			_LookUpOffsets();
			break;

		case kMsgLookedUp:
			_OffsetLookedUp(message);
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


bool
SetupWindow::QuitRequested()
{
	if (fInstaller >= 0) {
		(new BAlert("install", B_TRANSLATE("Please wait for the installation to finish."),
			B_TRANSLATE("OK")))->Go(NULL);
		return false;
	}
	return true;
}


void
SetupWindow::WindowActivated(bool active)
{
	// coming back from Preferences or the Library window, where things may have changed
	if (active)
		_Refresh();
}


typedef std::vector<std::pair<BString, std::vector<const MusicIndex*>>> DriveList;


// the drives that can hold indexes, with the recommended ones each lacks
static DriveList
DriveIndexes()
{
	DriveList drives;
	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		if (!VolumeSupportsQueries(volume.Device()))
			continue;
		char name[B_FILE_NAME_LENGTH] = "";
		volume.GetName(name);
		drives.push_back({ BString(name), MissingRecommendedIndexes(volume.Device()) });
	}
	return drives;
}


// the names of the indexes some drive lacks, each once, without the Audio:/Media: twins
static BString
IndexNames(const DriveList& drives)
{
	std::vector<const MusicIndex*> seen;
	BString names;
	for (const auto& drive : drives) {
		for (const MusicIndex* index : drive.second) {
			if (index->twin || std::find(seen.begin(), seen.end(), index) != seen.end())
				continue;
			seen.push_back(index);
			if (!names.IsEmpty())
				names << ", ";
			names << IndexLabel(index->attribute);
		}
	}
	return names;
}


void
SetupWindow::_Refresh()
{
	auto show = [this](int32 index, bool done, const char* state, const BString& recommended) {
		fState[index]->SetText(BString(done ? "\xE2\x9C\x94 " : "\xE2\x97\x8F ") << state);
		fRecommended[index]->SetText(recommended.String());
	};

	BString packages;
	for (int32 i = 0; i < kToolCount; i++) {
		if (!IsInstalled(kTools[i].command))
			packages << (packages.IsEmpty() ? "" : ", ") << kTools[i].package;
	}
	const bool tools = packages.IsEmpty();
	show(0, tools, tools ? B_TRANSLATE("Ready") : B_TRANSLATE("Missing"),
		tools ? BString(B_TRANSLATE("Recommended: all installed."))
			: BString(B_TRANSLATE("Recommended: install ")) << packages << ".");
	fInstall->SetLabel(fInstaller >= 0 ? B_TRANSLATE("Installing" B_UTF8_ELLIPSIS)
		: B_TRANSLATE("Install" B_UTF8_ELLIPSIS));
	fInstall->SetEnabled(!tools && fInstaller < 0);

	Settings settings;
	settings.Load();
	bool folders = false;
	for (int32 i = 0; i < FORMAT_COUNT; i++) {
		folders = folders
			|| (settings.formats[i].enabled && !settings.formats[i].folder.IsEmpty());
	}
	show(1, folders, folders ? B_TRANSLATE("Set") : B_TRANSLATE("Not set"),
		BString(B_TRANSLATE("Recommended: one folder for each format you use, such as lossless "
			"and MP3.")));

	AttributeStatus attributes;
	const bool known = CheckAttributes(attributes) == B_OK;
	const bool columns = known && attributes.missing == 0 && attributes.different == 0;
	BString count;
	count << attributes.missing + attributes.different;
	show(2, columns, columns ? B_TRANSLATE("Added") : B_TRANSLATE("Not added"),
		columns ? BString(B_TRANSLATE("Recommended: all added."))
			: BString(B_TRANSLATE("Recommended: add all ")) << count << B_TRANSLATE(", such as "
				"album artist, disc and track totals, and how each file was ripped."));
	fAttributes->SetEnabled(known && !columns);

	DriveList drives = DriveIndexes();
	BString drivesLacking;
	int32 lacking = 0;
	for (const auto& drive : drives) {
		if (drive.second.empty())
			continue;
		drivesLacking << (drivesLacking.IsEmpty() ? "" : ", ") << drive.first;
		int32 own = 0;
		for (const MusicIndex* index : drive.second)
			own += index->twin ? 0 : 1;
		lacking = std::max(lacking, own);
	}
	const bool indexed = drivesLacking.IsEmpty();
	show(3, indexed, indexed ? B_TRANSLATE("Added") : B_TRANSLATE("Missing"),
		indexed ? BString(B_TRANSLATE("Recommended: all added on every drive."))
			: BString(B_TRANSLATE("Recommended: add the ")) << lacking
				<< B_TRANSLATE(" missing ones on ") << drivesLacking << ".");
	fIndexes->SetEnabled(!indexed);

	const bool verify = settings.checkAccurateRip && settings.checkCTDB && settings.repairCTDB;
	show(4, verify, verify ? B_TRANSLATE("On") : B_TRANSLATE("Partly off"),
		BString(B_TRANSLATE("Recommended: AccurateRip and CUETools Database checks, and repair.")));

	const bool offset = settings.driveOffsets.CountNames(B_ANY_TYPE) > 0;
	show(5, offset, fLookingUp ? B_TRANSLATE("Looking up") : offset ? B_TRANSLATE("Offset saved")
			: B_TRANSLATE("Not set"),
		BString(B_TRANSLATE("Recommended: look up its offset (Apply all does it, from the disc in the drive).")));

	show(6, settings.useMusicBrainz, settings.useMusicBrainz ? B_TRANSLATE("MusicBrainz on")
		: B_TRANSLATE("MusicBrainz off"),
		BString(B_TRANSLATE("Recommended: MusicBrainz, CD-Text and Haiku's lookup. Discogs and gnudb "
			"are optional.")));
	const bool pending = (known && !columns) || !indexed || !offset;
	fAll->SetEnabled(pending || !offset);
	fAllNote->SetText(pending ? "" : B_TRANSLATE("Everything recommended is set up."));
}


void
SetupWindow::_AddAttributes(bool all)
{
	AttributeStatus attributes;
	if (CheckAttributes(attributes) != B_OK
			|| (attributes.missing == 0 && attributes.different == 0))
		return;
	BString text(B_TRANSLATE("Add these attributes to Haiku's audio file type? Others "
		"already there are kept."));
	text << "\n\n" << attributes.missingNames;
	if (!attributes.differentNames.IsEmpty())
		text << (attributes.missingNames.IsEmpty() ? "" : ", ") << attributes.differentNames;
	if (!all && !Confirm(text, B_TRANSLATE("Add")))
		return;
	if (RegisterAttributes() != B_OK) {
		(new BAlert("attributes", B_TRANSLATE("The attributes couldn't be added."),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT))->Go(NULL);
	}
	_Refresh();
}


void
SetupWindow::_AddIndexes(bool all)
{
	DriveList drives = DriveIndexes();
	BString text(B_TRANSLATE("Add these indexes?"));
	bool any = false;
	for (const auto& drive : drives) {
		if (drive.second.empty())
			continue;
		any = true;
		text << "\n\n" << drive.first << ": " << IndexNames({ drive });
	}
	if (!any || (!all && !Confirm(text, B_TRANSLATE("Add"))))
		return;
	BVolumeRoster roster;
	BVolume volume;
	bool failed = false;
	while (roster.GetNextVolume(&volume) == B_OK) {
		if (!VolumeSupportsQueries(volume.Device()))
			continue;
		for (const MusicIndex* index : MissingRecommendedIndexes(volume.Device()))
			failed = AddIndex(volume.Device(), *index) != B_OK || failed;
	}
	if (failed) {
		(new BAlert("indexes", B_TRANSLATE("Some indexes couldn't be added."),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT))->Go(NULL);
	}
	_Refresh();
}


void
SetupWindow::_Install()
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



// each drive with no offset yet, one after another: the check reads from the disc in it
void
SetupWindow::_LookUpOffsets()
{
	if (fLookingUp)
		return;
	if (RipInProgress()) {
		(new BAlert("busy", B_TRANSLATE("Wait for the rip to finish; the lookup needs the "
			"drive."), B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	Settings settings;
	settings.Load();
	fToLookUp.clear();
	for (const DriveInfo& drive : FindOpticalDrives()) {
		if (!settings.driveOffsets.HasInt32(drive.Name().String()))
			fToLookUp.push_back(drive);
	}
	fLookupReport = "";
	if (fToLookUp.empty())
		return;
	fLookingUp = true;
	_Refresh();
	StartOffsetLookup(fToLookUp.back(), BMessenger(this), kMsgLookedUp);
}


void
SetupWindow::_OffsetLookedUp(BMessage* message)
{
	LookupOutcome outcome = DescribeLookup(*message);
	if (outcome.apply) {
		BMessage store(kMsgDriveOffset);
		store.AddString("drive", outcome.drive);
		store.AddInt32("offset", outcome.offset);
		store.AddString("source", outcome.source);
		fOwner.SendMessage(&store);
	} else if (!outcome.text.IsEmpty()) {
		fLookupReport << outcome.drive << ": " << outcome.text << "\n";
	}
	fToLookUp.pop_back();
	if (!fToLookUp.empty()) {
		StartOffsetLookup(fToLookUp.back(), BMessenger(this), kMsgLookedUp);
		return;
	}
	fLookingUp = false;
	if (!fLookupReport.IsEmpty())
		(new BAlert("offset", fLookupReport, B_TRANSLATE("OK")))->Go(NULL);
	_Refresh();
}
