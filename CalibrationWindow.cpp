#include "CalibrationWindow.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TextControl.h>

#include <errno.h>
#include <stdlib.h>

#include "DriveOffsets.h"
#include "Ripper.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CalibrationWindow"


enum {
	kMsgDriveChosen = 'caDr',
	kMsgOffsetTyped = 'caTy',
	kMsgOpenList = 'caLs',
	kMsgSave = 'caOk',
	kMsgForget = 'caFg',
	kMsgRefresh = 'caRf',
	kMsgLookUp = 'caLu',
	kMsgLookedUp = 'caLd'
};

// a person reads this page in the browser; the app doesn't fetch from it
static const char* kOffsetList = "http://www.accuraterip.com/driveoffsets.htm";
// real drives are within a few thousand samples
static const long kLargestOffset = 3000;


// Accepts "+102", "102" or "-30".
static bool
ParseOffset(const char* text, int32& offset)
{
	char* end = NULL;
	errno = 0;
	long value = strtol(text, &end, 10);
	while (end != NULL && *end == ' ')
		end++;
	if (end == text || end == NULL || *end != '\0' || errno != 0
		|| value < -kLargestOffset || value > kLargestOffset)
		return false;
	offset = value;
	return true;
}


struct LookUpRequest {
	DriveInfo	drive;
	BMessenger	target;
};


static int32
LookUpThread(void* data)
{
	LookUpRequest* request = static_cast<LookUpRequest*>(data);
	std::vector<OffsetEntry> matches;
	status_t status = LookUpOffsets(request->drive, matches);

	BMessage message(kMsgLookedUp);
	message.AddString("drive", request->drive.Name());
	message.AddInt32("status", status);
	bool oneAnswer = !matches.empty();
	for (const OffsetEntry& entry : matches) {
		oneAnswer = oneAnswer && entry.offset == matches[0].offset;
		message.AddString("name", entry.name);
		message.AddInt32("offset", entry.offset);
		message.AddInt32("submissions", entry.submissions);
		message.AddString("agreement", entry.agreement);
	}
	// only entries under this drive's own maker are applied without asking
	BString listed = matches.empty() ? BString() : matches[0].name;
	bool ownMaker = listed.IFindFirst(request->drive.vendor) == 0
		|| (request->drive.vendor == "HL-DT-ST" && listed.IFindFirst("LG Electronics") == 0)
		|| (request->drive.vendor == "MATSHITA" && listed.IFindFirst("Panasonic") == 0);
	message.AddBool("apply", status == B_OK && oneAnswer && ownMaker);

	if (status == B_OK && oneAnswer && ownMaker) {
		bool consistent = false, applied = false;
		status_t check = CheckOffset(request->drive, matches[0].offset, consistent, applied);
		message.AddInt32("check", check);
		message.AddBool("consistent", consistent);
		message.AddBool("applied", applied);
	}
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


CalibrationWindow::CalibrationWindow(const BMessenger& owner, const BMessage& offsets,
	const BMessage& sources)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Drive Calibration"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fOwner(owner),
	fOffsets(offsets),
	fSources(sources),
	fBusy(false),
	fDrive(0)
{
	fDriveMenu = new BMenuField("drive", B_TRANSLATE("Drive:"), new BPopUpMenu(""));
	fDetails = new BStringView("details", "");
	fOffset = new BTextControl("offset", B_TRANSLATE("Read offset correction (samples):"),
		"", NULL);
	fOffset->SetModificationMessage(new BMessage(kMsgOffsetTyped));
	fMeaning = new BStringView("meaning", "");
	fState = new BStringView("state", "");
	fState->SetFont(be_bold_font);
	fSave = new BButton("save", B_TRANSLATE("Save"), new BMessage(kMsgSave));
	fForget = new BButton("forget", B_TRANSLATE("Remove"), new BMessage(kMsgForget));
	fLookUp = new BButton("look up", B_TRANSLATE("Look up, apply and check"),
		new BMessage(kMsgLookUp));
	fCheck = new BStringView("check", "");

	auto note = [](const char* text) {
		return new BStringView(NULL, text);
	};

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fDriveMenu)
			.Add(new BButton("refresh", B_TRANSLATE("Refresh"), new BMessage(kMsgRefresh)))
		.End()
		.Add(fDetails)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_VERTICAL, 0)
			.Add(note(B_TRANSLATE("Each drive model starts reading a little early or late. "
				"The offset corrects that.")))
			.Add(note(B_TRANSLATE("The button fetches AccurateRip's public drive list once "
				"and applies your drive's entry.")))
			.Add(note(B_TRANSLATE("With an audio CD in, it also checks that the drive "
				"reads consistently.")))
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fLookUp)
			.Add(new BButton("list", B_TRANSLATE("Open AccurateRip's drive list"),
				new BMessage(kMsgOpenList)))
			.AddGlue()
		.End()
		.Add(fOffset)
		.Add(fMeaning)
		.Add(fState)
		.Add(fCheck)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_VERTICAL, 0)
			.Add(note(B_TRANSLATE("Used only with direct reading. It doesn't check that a "
				"rip is accurate.")))
			.Add(note(B_TRANSLATE("The few samples that fall outside the disc's audio are "
				"saved as silence.")))
			.Add(note(B_TRANSLATE("Offsets: AccurateRip (accuraterip.com). Comparing rips "
				"with its database isn't available yet.")))
		.End()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(fForget)
			.Add(fSave)
		.End();

	_FillDrives();
	CenterOnScreen();
}


void
CalibrationWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCalibrationShow:
			Activate();
			break;

		case kMsgRefresh:
			_FillDrives();
			break;

		case kMsgDriveChosen:
			fDrive = message->GetInt32("index", 0);
			_ShowDrive();
			break;

		case kMsgOffsetTyped:
			_CheckEntry();
			break;

		case kMsgOpenList:
		{
			const char* arguments[] = { kOffsetList };
			status_t status = be_roster->Launch("application/x-vnd.Be.URL.http", 1,
				arguments);
			if (status != B_OK && status != B_ALREADY_RUNNING) {
				BString text(B_TRANSLATE("Couldn't open a web browser. The list is at:"));
				text << "\n" << kOffsetList;
				(new BAlert("browser", text, B_TRANSLATE("OK")))->Go(NULL);
			}
			break;
		}

		case kMsgLookUp:
			_LookUp();
			break;

		case kMsgLookedUp:
			_LookedUp(message);
			break;

		case kMsgSave:
			_Save(false);
			break;

		case kMsgForget:
			_Save(true);
			break;

		default:
			BWindow::MessageReceived(message);
	}
}


void
CalibrationWindow::_FillDrives()
{
	BMenu* menu = fDriveMenu->Menu();
	menu->RemoveItems(0, menu->CountItems(), true);
	fDrives = FindOpticalDrives();
	if (fDrive >= (int32)fDrives.size())
		fDrive = 0;
	for (size_t i = 0; i < fDrives.size(); i++) {
		BMessage* message = new BMessage(kMsgDriveChosen);
		message->AddInt32("index", i);
		BMenuItem* item = new BMenuItem(fDrives[i].Name(), message);
		item->SetMarked((int32)i == fDrive);
		menu->AddItem(item);
	}
	menu->SetTargetForItems(this);
	_ShowDrive();
}


void
CalibrationWindow::_ShowDrive()
{
	fCheck->SetText("");
	fLookUp->SetEnabled(!fBusy && !fDrives.empty());
	if (fDrives.empty()) {
		fDetails->SetText(B_TRANSLATE("No CD or DVD drive was found."));
		fOffset->SetText("");
		fOffset->SetEnabled(false);
		fState->SetText("");
		fMeaning->SetText("");
		fSave->SetEnabled(false);
		fForget->SetEnabled(false);
		return;
	}

	const DriveInfo& drive = fDrives[fDrive];
	BString details;
	details.SetToFormat(B_TRANSLATE("Vendor: %s    Model: %s    Firmware: %s"),
		drive.vendor.String(), drive.model.String(), drive.firmware.String());
	fDetails->SetText(details);

	int32 offset = 0;
	bool saved = fOffsets.FindInt32(drive.Name(), &offset) == B_OK;
	BString entry;
	if (saved)
		entry.SetToFormat("%+d", (int)offset);
	fOffset->SetEnabled(true);
	fOffset->SetText(entry);
	if (saved) {
		BString state;
		BString source = fSources.GetString(drive.Name(), "");
		if (source.IsEmpty())
			source = B_TRANSLATE("entered by you");
		state.SetToFormat(B_TRANSLATE("Saved: %+d samples, %s. Not verified."), (int)offset,
			source.String());
		fState->SetText(state);
	} else
		fState->SetText(B_TRANSLATE("Not calibrated. No correction is applied."));
	fForget->SetEnabled(saved);
	_CheckEntry();
}


void
CalibrationWindow::_CheckEntry()
{
	int32 offset = 0;
	bool valid = !fDrives.empty() && ParseOffset(fOffset->Text(), offset);
	BString meaning;
	if (valid)
		meaning.SetToFormat(B_TRANSLATE("%+d samples = %+d bytes"), (int)offset,
			(int)offset * 4);
	else if (fOffset->Text()[0] != '\0')
		meaning = B_TRANSLATE("Enter a whole number from -3000 to +3000.");
	fMeaning->SetText(meaning);
	fSave->SetEnabled(valid);
}


void
CalibrationWindow::_Save(bool forget)
{
	if (fDrives.empty())
		return;
	int32 offset = 0;
	if (!forget && !ParseOffset(fOffset->Text(), offset))
		return;
	_Store(fDrives[fDrive].Name(), forget ? NULL : &offset, "");
	_ShowDrive();
}


void
CalibrationWindow::_Store(const BString& name, const int32* offset, const BString& source)
{
	BMessage message(kMsgCalibrationSaved);
	message.AddString("drive", name);
	fOffsets.RemoveName(name);
	fSources.RemoveName(name);
	if (offset != NULL) {
		fOffsets.AddInt32(name, *offset);
		message.AddInt32("offset", *offset);
		if (!source.IsEmpty()) {
			fSources.AddString(name, source);
			message.AddString("source", source);
		}
	}
	fOwner.SendMessage(&message);
}


void
CalibrationWindow::_LookUp()
{
	if (fBusy || fDrives.empty())
		return;
	if (RipInProgress()) {
		(new BAlert("busy", B_TRANSLATE("Wait for the rip to finish; the check needs the "
			"drive."), B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	fBusy = true;
	fLookUp->SetEnabled(false);
	fCheck->SetText(B_TRANSLATE("Looking up the drive" B_UTF8_ELLIPSIS));
	LookUpRequest* request = new LookUpRequest{ fDrives[fDrive], BMessenger(this) };
	resume_thread(spawn_thread(LookUpThread, "offset lookup", B_NORMAL_PRIORITY, request));
}


void
CalibrationWindow::_LookedUp(BMessage* message)
{
	fBusy = false;
	BString name = message->GetString("drive", "");
	status_t status = message->GetInt32("status", B_ERROR);

	if (status != B_OK) {
		_ShowDrive();
		fCheck->SetText(status == B_BAD_DATA
			? B_TRANSLATE("The page didn't look like the drive list. Nothing changed.")
			: B_TRANSLATE("Couldn't fetch the list. Nothing changed."));
		return;
	}
	if (!message->GetBool("apply", false)) {
		_ShowDrive();
		BString entries;
		const char* listed;
		for (int32 i = 0; message->FindString("name", i, &listed) == B_OK; i++) {
			BString line;
			line.SetToFormat(B_TRANSLATE("%s: %+d (%d submissions, %s agree)"), listed,
				(int)message->GetInt32("offset", i, 0),
				(int)message->GetInt32("submissions", i, 0),
				message->GetString("agreement", i, ""));
			entries << "\n" << line;
		}
		if (entries.IsEmpty()) {
			fCheck->SetText(B_TRANSLATE("This drive isn't in the list. Nothing changed."));
			return;
		}
		fCheck->SetText(B_TRANSLATE("No single answer for this drive. Nothing changed."));
		BString text(B_TRANSLATE("These entries could be your drive. None was applied; you "
			"can enter one yourself."));
		text << "\n" << entries;
		(new BAlert("entries", text, B_TRANSLATE("OK")))->Go(NULL);
		return;
	}

	int32 offset = message->GetInt32("offset", 0, 0);
	BString source;
	source.SetToFormat(B_TRANSLATE("from AccurateRip's list (%d submissions, %s agree)"),
		(int)message->GetInt32("submissions", 0, 0),
		message->GetString("agreement", 0, ""));
	_Store(name, &offset, source);
	_ShowDrive();

	status_t check = message->GetInt32("check", B_ERROR);
	const char* result;
	if (check == B_ENTRY_NOT_FOUND)
		result = B_TRANSLATE("Applied. Drive check skipped: no audio CD in this drive.");
	else if (check != B_OK)
		result = B_TRANSLATE("Applied, but the drive check couldn't read the disc.");
	else if (!message->GetBool("consistent", false))
		result = B_TRANSLATE("Applied. Warning: two reads of the same audio differed.");
	else if (!message->GetBool("applied", false))
		result = B_TRANSLATE("Applied. Warning: the samples didn't move as expected.");
	else {
		result = B_TRANSLATE("Drive check passed. This doesn't prove the offset is right.");
	}
	fCheck->SetText(result);
}

