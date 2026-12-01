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
	kMsgCalibrationLookUp = 'caLu',
	kMsgRefresh = 'caRf',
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
		new BMessage(kMsgCalibrationLookUp));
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
			.Add(note(B_TRANSLATE("Used with direct and careful reading. It doesn't check that "
				"a rip is accurate.")))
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
		{
			BString name;
			if (message->FindString("drive", &name) == B_OK) {
				for (size_t i = 0; i < fDrives.size(); i++) {
					if (fDrives[i].Name() == name && (int32)i != fDrive) {
						fDrive = i;
						_FillDrives();
					}
				}
			}
			Activate();
			break;
		}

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

		case kMsgCalibrationLookUp:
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
	// saving the value already saved doesn't change where it came from
	BString name = fDrives[fDrive].Name();
	BString source;
	int32 saved;
	if (!forget && fOffsets.FindInt32(name, &saved) == B_OK && saved == offset)
		source = fSources.GetString(name, "");
	_Store(name, forget ? NULL : &offset, source);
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
	StartOffsetLookup(fDrives[fDrive], BMessenger(this), kMsgLookedUp);
}


void
CalibrationWindow::_LookedUp(BMessage* message)
{
	fBusy = false;
	LookupOutcome outcome = DescribeLookup(*message);
	if (outcome.apply)
		_Store(outcome.drive, &outcome.offset, outcome.source);
	_ShowDrive();
	fCheck->SetText(outcome.text);
	if (!outcome.candidates.IsEmpty()) {
		BString text(B_TRANSLATE("These entries could be your drive. None was applied; you "
			"can enter one yourself."));
		text << "\n" << outcome.candidates;
		(new BAlert("entries", text, B_TRANSLATE("OK")))->Go(NULL);
	}
}
