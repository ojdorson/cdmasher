#include "TagSyncWindow.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <Entry.h>
#include <FilePanel.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <StringView.h>

#include <algorithm>

#include "TagSync.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TagSyncWindow"


enum {
	kMsgChoose = 'tsCh',
	kMsgCheck = 'tsCk',
	kMsgUpdate = 'tsUp',
	kMsgStop = 'tsSp',
	kMsgDone = 'tsDn'
};


struct SyncRequest {
	std::vector<BString>	folders;
	bool				apply;
	BMessenger			target;
	std::atomic<bool>*	cancel;
};


static int32
SyncThread(void* data)
{
	SyncRequest* request = static_cast<SyncRequest*>(data);
	TagSyncReport report = SyncTagsInFolders(request->folders, request->apply,
		request->target, *request->cancel);

	BMessage done(kMsgDone);
	done.AddInt32("files", report.files);
	done.AddInt32("matched", report.matched);
	done.AddInt32("changed", report.changed);
	done.AddInt32("failed", report.failed);
	done.AddString("first failure", report.firstFailure);
	done.AddBool("applied", request->apply);
	done.AddBool("canceled", *request->cancel);
	request->target.SendMessage(&done);
	delete request;
	return 0;
}


TagSyncWindow::TagSyncWindow(const std::vector<BString>& folders)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Update tags from attributes"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE),
	fPanel(NULL),
	fThread(-1),
	fCancel(false),
	fApplying(false)
{
	BGroupView* names = new BGroupView(B_VERTICAL, 0);
	for (size_t i = 0; i < std::max(folders.size(), (size_t)1); i++) {
		BStringView* name = new BStringView("folder", "");
		name->SetFont(be_bold_font);
		name->SetTruncation(B_TRUNCATE_MIDDLE);
		name->SetExplicitMinSize(BSize(be_plain_font->Size() * 30, B_SIZE_UNSET));
		name->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		names->AddChild(name);
		fFolderNames.push_back(name);
	}
	fStatus = new BStringView("status", "");
	fStatus->SetTruncation(B_TRUNCATE_MIDDLE);
	fStatus->SetExplicitMinSize(BSize(be_plain_font->Size() * 30, B_SIZE_UNSET));
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	BButton* choose = new BButton("choose", B_TRANSLATE("Folder" B_UTF8_ELLIPSIS),
		new BMessage(kMsgChoose));
	fCheck = new BButton("check", B_TRANSLATE("Check"), new BMessage(kMsgCheck));
	fUpdate = new BButton("update", B_TRANSLATE("Update tags"),
		new BMessage(kMsgUpdate));
	fStop = new BButton("stop", B_TRANSLATE("Stop"), new BMessage(kMsgStop));

	auto note = [](const char* text) { return new WrappedText(text); };
	WrappedText* warning = note(B_TRANSLATE("Clicking Update tags changes the tags inside the "
		"audio files in the folders above, and in the folders in them, to match their "
		"attributes."));
	warning->SetItalic(B_TRANSLATE("Update tags"));
	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(note(B_TRANSLATE("Changes made to a file's attributes, in Tracker for example, "
			"don't reach the tags inside it. "
			"This copies them in, for MP3, Apple Lossless, AAC, FLAC, Ogg "
			"Vorbis and Opus files.")))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(names, 10)
			.Add(choose)
		.End()
		.Add(fStatus)
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(warning)
		.AddGroup(B_HORIZONTAL)
			.Add(fCheck)
			.AddGlue()
			.Add(fStop)
			.Add(fUpdate)
		.End();

	_SetFolders(folders);
	FitWindowToText(this);
	CenterOnScreen();
}


TagSyncWindow::~TagSyncWindow()
{
	delete fPanel;
}


bool
TagSyncWindow::QuitRequested()
{
	if (fThread >= 0) {
		fCancel = true;
		status_t result;
		wait_for_thread(fThread, &result);
	}
	return true;
}


void
TagSyncWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgTagSyncShow:
			Activate();
			break;

		case kMsgChoose:
		{
			if (fPanel == NULL) {
				BMessenger target(this);
				fPanel = new BFilePanel(B_OPEN_PANEL, &target, NULL, B_DIRECTORY_NODE, false,
					NULL, NULL, true);
				fPanel->Window()->SetTitle(B_TRANSLATE("Choose a folder"));
			}
			fPanel->Show();
			break;
		}

		case B_REFS_RECEIVED:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK) {
				BPath path(&ref);
				_SetFolders({ path.Path() });
			}
			break;
		}

		case kMsgCheck:
			_Start(false);
			break;

		case kMsgUpdate:
			_Start(true);
			break;

		case kMsgStop:
			fCancel = true;
			break;

		case kMsgTagSyncProgress:
		{
			BString text;
			text.SetToFormat(fApplying ? B_TRANSLATE("Files checked: %d. Updated: %d.")
				: B_TRANSLATE("Files checked: %d. To update: %d."),
				(int)message->GetInt32("files", 0), (int)message->GetInt32("changed", 0));
			if (fThread >= 0)
				fStatus->SetText(text);
			break;
		}

		case kMsgDone:
			_Finished(message);
			break;

		default:
			BWindow::MessageReceived(message);
	}
}


void
TagSyncWindow::_SetFolders(const std::vector<BString>& folders)
{
	fFolders = folders;
	for (size_t i = 0; i < fFolderNames.size(); i++) {
		BStringView* name = fFolderNames[i];
		const char* path = i < folders.size() ? folders[i].String() : "";
		name->SetText(i == 0 && folders.empty() ? B_TRANSLATE("No folder chosen") : path);
		name->SetToolTip(path);
		bool wanted = i == 0 || i < folders.size();
		if (!wanted && !name->IsHidden(name))
			name->Hide();
	}
	fStatus->SetText("");
	_UpdateControls();
}


void
TagSyncWindow::_Start(bool apply)
{
	if (fThread >= 0 || fFolders.empty())
		return;
	fCancel = false;
	fApplying = apply;
	fStatus->SetText(apply ? B_TRANSLATE("Updating" B_UTF8_ELLIPSIS)
		: B_TRANSLATE("Checking" B_UTF8_ELLIPSIS));
	SyncRequest* request = new SyncRequest{ fFolders, apply, BMessenger(this), &fCancel };
	fThread = spawn_thread(SyncThread, "tag sync", B_LOW_PRIORITY, request);
	resume_thread(fThread);
	_UpdateControls();
}


void
TagSyncWindow::_Finished(BMessage* message)
{
	fThread = -1;
	bool applied = message->GetBool("applied", false);
	int32 files = message->GetInt32("files", 0);
	int32 changed = message->GetInt32("changed", 0);
	int32 failed = message->GetInt32("failed", 0);

	BString text;
	if (files == 0)
		text = B_TRANSLATE("No audio files found there.");
	else if (applied) {
		text.SetToFormat(B_TRANSLATE("Files checked: %d. Updated: %d. Already matching: %d."),
			(int)files, (int)changed, (int)message->GetInt32("matched", 0));
	} else if (changed == 0) {
		text.SetToFormat(B_TRANSLATE("Files checked: %d. Every tag already matches."),
			(int)files);
	} else {
		text.SetToFormat(B_TRANSLATE("Files checked: %d. Tags to update in %d of them."),
			(int)files, (int)changed);
	}
	if (failed > 0) {
		BString extra;
		extra.SetToFormat(B_TRANSLATE(" Couldn't read or write: %d."), (int)failed);
		text << extra;
	}
	if (message->GetBool("canceled", false))
		text.Prepend(BString(B_TRANSLATE("Stopped.")) << " ");
	fStatus->SetText(text);
	fStatus->SetToolTip(text.String());
	_UpdateControls();

	if (failed > 0) {
		BString report(text);
		report << "\n\n" << B_TRANSLATE("The first one:") << "\n"
			<< message->GetString("first failure", "");
		(new BAlert("report", report, B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go(NULL);
	}
}


void
TagSyncWindow::_UpdateControls()
{
	bool idle = fThread < 0;
	bool ready = idle && !fFolders.empty();
	fCheck->SetEnabled(ready);
	fUpdate->SetEnabled(ready);
	fStop->SetEnabled(!idle);
}
