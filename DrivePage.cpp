#include "DrivePage.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <ControlLook.h>
#include <Font.h>
#include <Layout.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TextControl.h>

#include <errno.h>
#include <math.h>
#include <stdlib.h>

#include "DriveOffsets.h"
#include "Ripper.h"
#include "WrappedText.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DrivePage"


enum {
	kMsgDriveChosen = 'caDr',
	kMsgOffsetTyped = 'caTy',
	kMsgOpenURL = 'caUr',
	kMsgCommit = 'caCm',
	kMsgLookUpDrive = 'caLu',
	kMsgRefresh = 'caRf',
	kMsgDrivesFound = 'caDf',
	kMsgOption = 'caOn',
	kMsgLookedUp = 'caLd'
};

// a person reads this page in the browser; the app doesn't fetch from it
static const char* kOffsetList = "http://www.accuraterip.com/driveoffsets.htm";
static const char* kParanoiaPage = "https://github.com/rocky/libcdio-paranoia";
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


DrivePage::DrivePage(const BMessenger& owner, const BMessage& offsets,
	const BMessage& sources, const BMessage& warmUpChoices, bool warmUpDefault, bool careful)
	:
	BGroupView(B_TRANSLATE("Drive"), B_VERTICAL, B_USE_SMALL_SPACING),
	fOwner(owner),
	fOffsets(offsets),
	fSources(sources),
	fWarmUpChoices(warmUpChoices),
	fWarmUpDefault(warmUpDefault),
	fBusy(false),
	fDrive(0)
{
	fDriveMenu = new BMenuField("drive", B_TRANSLATE("Drive:"), new BPopUpMenu(""));
	fRefresh = new BButton("refresh", B_TRANSLATE("Refresh"), new BMessage(kMsgRefresh));
	fDetails = new BStringView("details", "");
	fDetails->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fOffset = new BTextControl("offset", NULL, "", NULL);
	fOffset->SetExplicitMinSize(BSize(be_plain_font->Size() * 10, B_SIZE_UNSET));
	fOffset->SetExplicitMaxSize(BSize(be_plain_font->Size() * 14, B_SIZE_UNSET));
	fOffset->SetToolTip(B_TRANSLATE("In samples; one sample is four bytes. Leave it empty "
		"for no correction."));
	fOffset->SetModificationMessage(new BMessage(kMsgOffsetTyped));
	fOffset->SetMessage(new BMessage(kMsgCommit));
	fState = new WrappedText("");
	fLookUp = new BButton("look up", B_TRANSLATE("Look up & apply"),
		new BMessage(kMsgLookUpDrive));
	fLookUp->SetToolTip(B_TRANSLATE("Fetches AccurateRip's public drive list, applies your "
		"drive's entry and, with an audio CD in, checks that the drive reads "
		"consistently."));
	fWarmUp = new BCheckBox("warm up", B_TRANSLATE("Warm up the drive before ripping"),
		new BMessage(kMsgOption));
	fCareful = new BCheckBox("careful", B_TRANSLATE("Careful reading"),
		new BMessage(kMsgOption));
	fCareful->SetValue(careful);

	auto paragraph = [](const char* text) {
		return new WrappedText(text);
	};
	auto heading = [](const char* text) {
		BStringView* view = new BStringView(NULL, text);
		view->SetFont(be_bold_font);
		view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		return view;
	};
	auto link = [this](WrappedText* text, const char* words, const char* url) {
		BMessage* open = new BMessage(kMsgOpenURL);
		open->AddString("url", url);
		text->SetLink(words, open, this);
	};
	link(fState, B_TRANSLATE("AccurateRip's list"), kOffsetList);
	WrappedText* careless = paragraph(B_TRANSLATE("Reads with paranoia, which rereads and "
		"compares each part, then checks the track against a separate read. It only shows "
		"that the reads agree: it doesn't verify accuracy or repair a damaged disc. Much "
		"slower."));
	link(careless, B_TRANSLATE("paranoia"), kParanoiaPage);

	// the option's name stands out; what it does lines up under its words
	fWarmUp->SetFont(be_bold_font);
	fCareful->SetFont(be_bold_font);
	font_height height;
	be_plain_font->GetHeight(&height);
	const float indent = ceilf(height.ascent + height.descent)
		+ be_control_look->DefaultLabelSpacing();

	// a routine that measures a drive's offset, speed and read errors is still to come
	BButton* evaluate = new BButton("evaluate", B_TRANSLATE("Evaluate this drive" B_UTF8_ELLIPSIS),
		NULL);
	evaluate->SetEnabled(false);
	evaluate->SetToolTip(B_TRANSLATE("Coming later: an automatic test of this drive."));

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_WINDOW_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fDriveMenu)
			.Add(fRefresh)
			.AddGlue()
		.End()
		.Add(fDetails)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(heading(B_TRANSLATE("Read offset")))
		.Add(paragraph(B_TRANSLATE("Each drive starts reading a little early or late. The "
			"offset corrects that, so tracks begin where they should. It doesn't verify "
			"that a rip was accurate.")))
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.Add(new BStringView(NULL, B_TRANSLATE("Offset (samples)")))
			.AddGroup(B_HORIZONTAL)
				.Add(fOffset, 0)
				.Add(fLookUp)
				.AddGlue()
			.End()
		.End()
		.Add(fState)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_VERTICAL, 0)
			.Add(fWarmUp)
			.AddGroup(B_VERTICAL, 0)
				.SetInsets(indent, 0, 0, 0)
				.Add(paragraph(B_TRANSLATE("Some drives pause if they've been idle. A warm-up "
					"read gets those pauses out of the way before the rip begins.")))
			.End()
		.End()
		.AddGroup(B_VERTICAL, 0)
			.Add(fCareful)
			.AddGroup(B_VERTICAL, 0)
				.SetInsets(indent, 0, 0, 0)
				.Add(careless)
			.End()
		.End()
		.AddGlue()
		.AddGroup(B_HORIZONTAL)
			.Add(evaluate)
			.AddGlue()
		.End();
}


void
DrivePage::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fRefresh->SetTarget(this);
	fOffset->SetTarget(this);
	fLookUp->SetTarget(this);
	fWarmUp->SetTarget(this);
	fCareful->SetTarget(this);
	_FillDrives();
}


void
DrivePage::SetCareful(bool careful)
{
	fCareful->SetValue(careful ? B_CONTROL_ON : B_CONTROL_OFF);
}


void
DrivePage::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgRefresh:
			Commit();
			_FillDrives();
			break;

		case kMsgDrivesFound:
		{
			void* drives;
			if (message->FindPointer("drives", &drives) == B_OK)
				_ShowDrives(static_cast<std::vector<DriveInfo>*>(drives));
			break;
		}

		case kMsgOption:
			_OptionChanged();
			break;

		case kMsgDriveChosen:
			Commit();
			fDrive = message->GetInt32("index", 0);
			_ShowDrive();
			break;

		case kMsgOffsetTyped:
			_CheckEntry();
			break;

		case kMsgOpenURL:
		{
			BString url = message->GetString("url", kOffsetList);
			const char* arguments[] = { url.String() };
			status_t status = be_roster->Launch("application/x-vnd.Be.URL.http", 1,
				arguments);
			if (status != B_OK && status != B_ALREADY_RUNNING) {
				BString text(B_TRANSLATE("Couldn't open a web browser. The page is at:"));
				text << "\n" << url;
				(new BAlert("browser", text, B_TRANSLATE("OK")))->Go(NULL);
			}
			break;
		}

		case kMsgLookUpDrive:
			_LookUp();
			break;

		case kMsgLookedUp:
			_LookedUp(message);
			break;

		case kMsgCommit:
			Commit();
			break;

		default:
			BGroupView::MessageReceived(message);
	}
}


struct DriveSearch {
	BMessenger	target;
};


// Asking each drive who it is takes a while, and a drive that is busy reading a disc keeps
// us waiting, so the search runs on its own thread.
static int32
DriveSearchThread(void* data)
{
	DriveSearch* search = static_cast<DriveSearch*>(data);
	BMessage found(kMsgDrivesFound);
	found.AddPointer("drives", new std::vector<DriveInfo>(FindOpticalDrives()));
	if (search->target.SendMessage(&found) != B_OK) {
		void* drives;
		found.FindPointer("drives", &drives);
		delete static_cast<std::vector<DriveInfo>*>(drives);
	}
	delete search;
	return 0;
}


void
DrivePage::_FillDrives()
{
	thread_id thread = spawn_thread(DriveSearchThread, "drive search", B_NORMAL_PRIORITY,
		new DriveSearch{ BMessenger(this) });
	if (thread >= 0)
		resume_thread(thread);
}


void
DrivePage::_ShowDrives(std::vector<DriveInfo>* drives)
{
	BMenu* menu = fDriveMenu->Menu();
	menu->RemoveItems(0, menu->CountItems(), true);
	fDrives = *drives;
	delete drives;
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
DrivePage::_SetState(const char* text)
{
	fState->SetText(text);
	if (Window() != NULL)
		FitWindowToText(Window());
}


void
DrivePage::_ShowOptions()
{
	bool any = !fDrives.empty();
	fWarmUp->SetEnabled(any);
	if (!any)
		return;
	BString name = fDrives[fDrive].Name();
	fWarmUp->SetValue(fWarmUpChoices.GetBool(name.String(), fWarmUpDefault));
}


// takes effect at once, like the settings in Preferences
void
DrivePage::_OptionChanged()
{
	if (fDrives.empty()) {
		BMessage changed(kMsgDriveOptions);
		changed.AddBool("careful", fCareful->Value() == B_CONTROL_ON);
		fOwner.SendMessage(&changed);
		return;
	}
	BString name = fDrives[fDrive].Name();
	bool warmUp = fWarmUp->Value() == B_CONTROL_ON;
	fWarmUpChoices.RemoveName(name.String());
	fWarmUpChoices.AddBool(name.String(), warmUp);

	BMessage changed(kMsgDriveOptions);
	changed.AddString("drive", name);
	changed.AddBool("warm up", warmUp);
	changed.AddBool("careful", fCareful->Value() == B_CONTROL_ON);
	fOwner.SendMessage(&changed);
}


void
DrivePage::_ShowDrive()
{
	_ShowOptions();
	fLookUp->SetEnabled(!fBusy && !fDrives.empty());
	if (fDrives.empty()) {
		fDetails->SetText(B_TRANSLATE("No CD or DVD drive was found."));
		fOffset->SetText("");
		fOffset->SetEnabled(false);
		_SetState("");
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
	_ShowState();
	_CheckEntry();
}


void
DrivePage::_ShowState()
{
	if (fDrives.empty())
		return;
	const DriveInfo& drive = fDrives[fDrive];
	int32 offset = 0;
	if (fOffsets.FindInt32(drive.Name(), &offset) == B_OK) {
		BString state;
		BString source = fSources.GetString(drive.Name(), "");
		if (source.IsEmpty())
			state = B_TRANSLATE("Entered by hand");
		else {
			// the source already starts "from"
			BString first(source.String(), 1);
			first.ToUpper();
			state = source;
			state.Remove(0, 1);
			state.Prepend(first);
		}
		_SetState(state);
	} else
		_SetState(B_TRANSLATE("Not calibrated. No correction is applied."));
}


void
DrivePage::_CheckEntry()
{
	int32 offset = 0;
	bool valid = !fDrives.empty() && ParseOffset(fOffset->Text(), offset);
	if (!valid && fOffset->Text()[0] != '\0') {
		_SetState(B_TRANSLATE("Enter a whole number from -3000 to +3000."));
		} else
		_ShowState();
}


void
DrivePage::Commit()
{
	if (fDrives.empty())
		return;
	BString name = fDrives[fDrive].Name();
	BString text(fOffset->Text());
	text.Trim();
	int32 saved = 0;
	bool hasSaved = fOffsets.FindInt32(name, &saved) == B_OK;

	if (text.IsEmpty()) {
		// an emptied field takes the correction away
		if (hasSaved) {
			_Store(name, NULL, "");
			_ShowState();
		}
		return;
	}
	int32 offset = 0;
	if (!ParseOffset(text.String(), offset))
		return;		// the line beneath the field says what's wrong
	if (hasSaved && saved == offset)
		return;
	_Store(name, &offset, "");
	_ShowState();
}


void
DrivePage::_Store(const BString& name, const int32* offset, const BString& source)
{
	BMessage message(kMsgDriveOffset);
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
DrivePage::_LookUp()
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
	_SetState(B_TRANSLATE("Looking up the drive" B_UTF8_ELLIPSIS));
	StartOffsetLookup(fDrives[fDrive], BMessenger(this), kMsgLookedUp);
}


void
DrivePage::_LookedUp(BMessage* message)
{
	fBusy = false;
	LookupOutcome outcome = DescribeLookup(*message);
	if (outcome.apply)
		_Store(outcome.drive, &outcome.offset, outcome.source);
	_ShowDrive();
	if (!outcome.text.IsEmpty()) {
		_SetState(outcome.text);
		}
	if (!outcome.candidates.IsEmpty()) {
		BString text(B_TRANSLATE("These entries could be your drive. None was applied; you "
			"can enter one yourself."));
		text << "\n" << outcome.candidates;
		(new BAlert("entries", text, B_TRANSLATE("OK")))->Go(NULL);
	}
}
