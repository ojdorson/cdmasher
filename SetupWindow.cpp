#include "SetupWindow.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <Volume.h>
#include <VolumeRoster.h>

#include "Indexes.h"
#include "Process.h"
#include "Setup.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SetupWindow"


enum {
	kMsgInstall = 'suIn',
	kMsgInstalled = 'suId'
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


SetupWindow::SetupWindow(const BMessenger& owner)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("CD Masher setup"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fOwner(owner),
	fInstaller(-1)
{
	float em = be_plain_font->Size();

	BGridLayout* tools = new BGridLayout(B_USE_DEFAULT_SPACING, 0);
	BView* toolView = new BView("tools", 0);
	toolView->SetLayout(tools);
	for (int32 i = 0; i < kToolCount; i++) {
		tools->AddView(new BStringView(NULL, kTools[i].command), 0, i);
		fTools[i] = new BStringView(NULL, "");
		tools->AddView(fTools[i], 1, i);
	}
	fInstall = new BButton("install", B_TRANSLATE("Install missing tools" B_UTF8_ELLIPSIS),
		new BMessage(kMsgInstall));

	BGridLayout* folders = new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING);
	BView* folderView = new BView("folders", 0);
	folderView->SetLayout(folders);
	for (int32 i = 0; i < FORMAT_COUNT; i++) {
		fFolders[i] = new BStringView(NULL, "");
		fFolders[i]->SetTruncation(B_TRUNCATE_MIDDLE);
		fFolders[i]->SetExplicitMinSize(BSize(em * 24, B_SIZE_UNSET));
		fFolders[i]->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		BMessage* choose = new BMessage(kMsgSetupChooseFolder);
		choose->AddInt32("format", i);
		BButton* button = new BButton(FormatName((Format)i), B_TRANSLATE("Choose" B_UTF8_ELLIPSIS),
			choose);
		folders->AddView(new BStringView(NULL, FormatName((Format)i)), 0, i);
		folders->AddView(fFolders[i], 1, i);
		folders->AddView(button, 2, i);
	}
	folders->SetColumnWeight(1, 10);

	fIndexes = new BStringView("index summary", "");
	fAttributes = new BStringView("attribute summary", "");

	fLayout = new BStringView("layout", "");
	fLayout->SetTruncation(B_TRUNCATE_MIDDLE);
	fLayout->SetExplicitMinSize(BSize(em * 20, B_SIZE_UNSET));
	fLayout->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fApplyLayout = new BCheckBox("apply layout",
		B_TRANSLATE("Use this layout for new album folders"),
		new BMessage(kMsgSetupApplyNew));
	BButton* model = new BButton("model", B_TRANSLATE("Copy a folder's layout" B_UTF8_ELLIPSIS),
		new BMessage(kMsgSetupChooseModel));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(new BStringView(NULL, B_TRANSLATE("Check what CD Masher needs. "
			"Nothing changes until you press a button.")))
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(Heading(B_TRANSLATE("Tools")))
		.Add(toolView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(fInstall)
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(Heading(B_TRANSLATE("Output folders")))
		.Add(folderView)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(Heading(B_TRANSLATE("Indexes and attributes")))
		.AddGroup(B_HORIZONTAL)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
				.Add(fIndexes)
				.Add(fAttributes)
			.End()
			.AddGlue()
			.Add(new BButton("indexes", B_TRANSLATE("Indexes and attributes" B_UTF8_ELLIPSIS),
				new BMessage(kMsgSetupIndexes)))
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(Heading(B_TRANSLATE("Folder layout")))
		.AddGroup(B_VERTICAL, 0)
			.Add(new BStringView(NULL, B_TRANSLATE("Arrange an album folder in Tracker, "
				"close its window, then copy its layout.")))
			.Add(new BStringView(NULL, B_TRANSLATE("Only folders with audio files get "
				"the layout.")))
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fLayout, 10)
			.Add(model)
		.End()
		.Add(fApplyLayout)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(new BButton("done", B_TRANSLATE("Done"), new BMessage(B_QUIT_REQUESTED)));

	// buttons in this window report to the owner
	fApplyLayout->SetTarget(fOwner);
	for (const char* name : { "MP3", "FLAC", "ALAC", "indexes", "model" }) {
		BButton* button = dynamic_cast<BButton*>(FindView(name));
		if (button != NULL)
			button->SetTarget(fOwner);
	}

	_Refresh();
	CenterOnScreen();
}


void
SetupWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSetupShow:
			Activate();
			break;

		case kMsgSetupFolders:
			for (int32 i = 0; i < FORMAT_COUNT; i++) {
				const char* folder = message->GetString("folder", i, "");
				fFolders[i]->SetText(folder);
				fFolders[i]->SetToolTip(folder);
			}
			{
				BString source = message->GetString("layout source", "");
				BString text;
				if (source.IsEmpty())
					text = B_TRANSLATE("No layout chosen yet.");
				else {
					text = B_TRANSLATE("Layout copied from: ");
					text << source;
				}
				fLayout->SetText(text);
				fLayout->SetToolTip(text.String());
				fApplyLayout->SetEnabled(!source.IsEmpty());
				fApplyLayout->SetValue(!source.IsEmpty()
					&& message->GetBool("apply layout", true));
			}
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
SetupWindow::WindowActivated(bool active)
{
	// indexes may have changed in another window
	if (active)
		_Refresh();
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
SetupWindow::_Refresh()
{
	bool missing = false;
	for (int32 i = 0; i < kToolCount; i++) {
		bool installed = IsInstalled(kTools[i].command);
		missing = missing || !installed;
		BString text(installed ? B_TRANSLATE("Installed") : B_TRANSLATE("Missing"));
		fTools[i]->SetText(text);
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
