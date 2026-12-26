#include "DrivePage.h"

#include <Alert.h>
#include "GuideLink.h"
#include "UserGuideWindow.h"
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

#include "AccurateRip.h"
#include "Disc.h"
#include "OffsetDetect.h"
#include "DriveCalibration.h"
#include "DriveLog.h"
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
	kMsgDetectOffset = 'caDt',
	kMsgDetected = 'caDd',
	kMsgRefresh = 'caRf',
	kMsgDrivesFound = 'caDf',
	kMsgOption = 'caOn',
	kMsgLookedUp = 'caLd',
	kMsgNameTyped = 'caNm',
	kMsgSpeedChosen = 'caSp',
	kMsgShowCalibration = 'caSh',
	kMsgCalibrate = 'caCb',
	kMsgCalibrateProgress = 'caCp',
	kMsgCalibrateDone = 'caCd'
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
	const BMessage& names, const BMessage& sources, const BMessage& warmUpChoices, bool warmUpDefault, bool careful)
	:
	BGroupView(B_TRANSLATE("Drive"), B_VERTICAL, B_USE_SMALL_SPACING),
	fOwner(owner),
	fOffsets(offsets),
	fNames(names),
	fSources(sources),
	fWarmUpChoices(warmUpChoices),
	fWarmUpDefault(warmUpDefault),
	fBusy(false),
	fDrive(0)
{
	fDriveMenu = new BMenuField("drive", B_TRANSLATE("Drive:"), new BPopUpMenu(""));
	fRefresh = new BButton("refresh", B_TRANSLATE("Refresh"), new BMessage(kMsgRefresh));
	fReport = new BButton("report", B_TRANSLATE("Drive report" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDrivesReport));
	fDetails = new BStringView("details", "");
	fDetails->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fName = new BTextControl("name", B_TRANSLATE("Name:"), "", new BMessage(kMsgNameTyped));
	fName->SetModificationMessage(new BMessage(kMsgNameTyped));
	fName->TextView()->SetMaxBytes(20);
	fName->SetToolTip(B_TRANSLATE("What the tab for this drive is called, up to 20 letters. "
		"Leave it empty to use the drive's model."));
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
	fDetect = new BButton("detect", B_TRANSLATE("Detect from a disc"),
		new BMessage(kMsgDetectOffset));
	fDetect->SetToolTip(B_TRANSLATE("For a drive the list doesn't have: reads a short stretch of "
		"each track of an audio CD in the drive and finds the offset at which it matches "
		"what other people's rips of that disc contain. Needs a disc AccurateRip knows."));
	fWarmUp = new BCheckBox("warm up", B_TRANSLATE("Warm up the drive before ripping"),
		new BMessage(kMsgOption));

	auto paragraph = [](const char* text) {
		return new WrappedText(text);
	};
	auto heading = [](const char* text) {
		BStringView* view = new BStringView(NULL, text);
		view->SetFont(be_bold_font);
		view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		return view;
	};
	WrappedText* offsetNote = paragraph(B_TRANSLATE("Each drive starts reading a little early or "
		"late. The offset corrects that. See User Guide."));
	auto link = [this](WrappedText* text, const char* words, const char* url) {
		BMessage* open = new BMessage(kMsgOpenURL);
		open->AddString("url", url);
		text->SetLink(words, open, this);
	};
	link(fState, B_TRANSLATE("AccurateRip's list"), kOffsetList);
	GuideLink(offsetNote, B_TRANSLATE("User Guide"), "Drive offset", this);
	WrappedText* careless = paragraph(B_TRANSLATE("Reads with paranoia, which rereads and "
		"compares each part, then checks the track against a separate read. It only shows "
		"that the reads agree: it doesn't verify accuracy or repair a damaged disc. Much "
		"slower."));
	link(careless, B_TRANSLATE("paranoia"), kParanoiaPage);

	// the option's name stands out; what it does lines up under its words
	fWarmUp->SetFont(be_bold_font);
	font_height height;
	be_plain_font->GetHeight(&height);
	const float indent = ceilf(height.ascent + height.descent)
		+ be_control_look->DefaultLabelSpacing();

	// the speed is chosen by hand or by calibrating, which reads from the disc in the drive
	BPopUpMenu* speedMenu = new BPopUpMenu("");
	{
		BMessage* none = new BMessage(kMsgSpeedChosen);
		none->AddInt32("speed", 0);
		speedMenu->AddItem(new BMenuItem(B_TRANSLATE("The drive's own default"), none));
		for (int32 speed : { 4, 8, 12, 16, 24, 32, 40, 48 }) {
			BMessage* message = new BMessage(kMsgSpeedChosen);
			message->AddInt32("speed", speed);
			BString label;
			label.SetToFormat("%d×", (int)speed);
			speedMenu->AddItem(new BMenuItem(label, message));
		}
	}
	fSpeed = new BMenuField("speed", B_TRANSLATE("Read speed:"), speedMenu);
	fCalibrate = new BButton("calibrate", B_TRANSLATE("Calibrate this drive" B_UTF8_ELLIPSIS),
		new BMessage(kMsgCalibrate));
	fCalibrate->SetToolTip(B_TRANSLATE("Reads part of the disc in the drive at a series of speeds "
		"and picks the fastest that runs cleanly, every time. Takes about a minute."));
	fCalibration = new WrappedText("");
	fCalibration->Hide();
	fSeeCalibration = new BButton("see calibration", B_TRANSLATE("See calibration" B_UTF8_ELLIPSIS),
		new BMessage(kMsgShowCalibration));

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_WINDOW_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fDriveMenu)
			.Add(fRefresh)
			.AddGlue()
		.End()
		.Add(fDetails)
		.Add(fName)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(heading(B_TRANSLATE("Read offset")))
		.Add(offsetNote)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.Add(new BStringView(NULL, B_TRANSLATE("Offset (samples)")))
			.AddGroup(B_HORIZONTAL)
				.Add(fOffset, 0)
				.Add(fLookUp)
				.Add(fDetect)
				.AddGlue()
			.End()
		.End()
		.Add(fState)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(heading(B_TRANSLATE("Read speed")))
		.Add(paragraph(B_TRANSLATE("Choose a supported speed, or click Calibrate and CD Masher will "
			"pick the fastest reliable speed.")))
		.AddGroup(B_HORIZONTAL)
			.Add(fSpeed)
			.Add(fCalibrate)
			.Add(fSeeCalibration)
			.AddGlue()
		.End()
		.Add(fCalibration)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_VERTICAL, 0)
			.Add(fWarmUp)
			.AddGroup(B_VERTICAL, 0)
				.SetInsets(indent, 0, 0, 0)
				.Add(paragraph(B_TRANSLATE("Some drives pause if they've been idle. A warm-up "
					"read gets those pauses out of the way before the rip begins.")))
			.End()
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(heading(B_TRANSLATE("Drive report")))
		.Add(paragraph(B_TRANSLATE("What CD Masher knows about your drives, to copy or send as a GitHub issue. "
			"It contains no personal information.")))
		.AddGroup(B_HORIZONTAL)
			.Add(fReport)
			.AddGlue()
		.End()
		.AddGlue();
	// careful reading is chosen in Preferences and on each drive's tab, not here
	delete careless;
}


void
DrivePage::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fRefresh->SetTarget(this);
	fReport->SetTarget(fOwner);
	fOffset->SetTarget(this);
	fName->SetTarget(this);
	fCalibrate->SetTarget(this);
	fSeeCalibration->SetTarget(this);
	fSpeed->Menu()->SetTargetForItems(this);
	fLookUp->SetTarget(this);
	fDetect->SetTarget(this);
	fWarmUp->SetTarget(this);
	_FillDrives();
}


void
DrivePage::SetCareful(bool careful)
{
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

		case kMsgSpeedChosen:
			_SpeedChosen(message->GetInt32("speed", 0));
			break;

		case kMsgGuideSection:
			fOwner.SendMessage(message);
			break;

		case kMsgShowCalibration:
		{
			if (fDrives.empty())
				break;
			const BString name = fDrives[fDrive].Name();
			BString text = fWarmUpChoices.GetString((BString("calib:") << name).String(), "");
			(new BAlert("calibration", BString(name) << ":\n\n" << text,
				B_TRANSLATE("OK")))->Go(NULL);
			break;
		}

		case kMsgCalibrate:
			_Calibrate();
			break;

		case kMsgCalibrateProgress:
			_CalibrationProgress(message);
			break;

		case kMsgCalibrateDone:
			_Calibrated(message);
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

		case kMsgDetectOffset:
			_Detect();
			break;

		case kMsgDetected:
			_Detected(message);
			break;

		case kMsgCommit:
			Commit();
			break;

		case kMsgNameTyped:
		{
			if (fDrives.empty())
				break;
			BString drive = fDrives[fDrive].Name();
			BString label(fName->Text());
			label.Trim();
			fNames.RemoveName(drive.String());
			if (!label.IsEmpty())
				fNames.AddString(drive.String(), label);
			BMessage named(kMsgDriveName);
			named.AddString("drive", drive);
			named.AddString("label", label);
			fOwner.SendMessage(&named);
			break;
		}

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
	// the drive asked for by whoever opened the page
	if (!fWantedDevice.IsEmpty()) {
		for (size_t i = 0; i < fDrives.size(); i++) {
			if (fDrives[i].device == fWantedDevice)
				fDrive = i;
		}
		fWantedDevice = "";
	}
	for (size_t i = 0; i < fDrives.size(); i++) {
		BMessage* message = new BMessage(kMsgDriveChosen);
		message->AddInt32("index", i);
		BMenuItem* item = new BMenuItem(fDrives[i].Name(), message);
		item->SetMarked((int32)i == fDrive);
		menu->AddItem(item);
	}
	menu->SetTargetForItems(this);
	fReport->SetLabel(fDrives.size() > 1 ? B_TRANSLATE("Report on all drives" B_UTF8_ELLIPSIS)
		: B_TRANSLATE("Drive report" B_UTF8_ELLIPSIS));
	_ShowDrive();
}


void
DrivePage::SelectDevice(const BString& device)
{
	fWantedDevice = device;
	// already listed: list them again with that one chosen
	if (!fDrives.empty())
		_ShowDrives(new std::vector<DriveInfo>(fDrives));
}


void
DrivePage::_SetState(const char* text)
{
	fState->SetText(text);
	if (Window() != NULL)
		FitWindowToText(Window(), true);
}


void
DrivePage::_ShowOptions()
{
	bool any = !fDrives.empty();
	fWarmUp->SetEnabled(any);
	const bool running = any && _Running(fDrives[fDrive].device);
	fSpeed->SetEnabled(any && !running);
	fCalibrate->SetEnabled(any);
	fCalibrate->SetLabel(running ? B_TRANSLATE("Stop")
		: B_TRANSLATE("Calibrate this drive" B_UTF8_ELLIPSIS));
	if (!any)
		return;
	BString name = fDrives[fDrive].Name();
	fWarmUp->SetValue(fWarmUpChoices.GetBool(name.String(), fWarmUpDefault));
	int32 speed = fWarmUpChoices.GetInt32((BString("speed:") << name).String(), 0);
	BMenu* speeds = fSpeed->Menu();
	for (int32 i = 0; i < speeds->CountItems(); i++) {
		int32 value = 0;
		speeds->ItemAt(i)->Message()->FindInt32("speed", &value);
		speeds->ItemAt(i)->SetMarked(value == speed);
	}
	_SetCalibrationText(running ? fRuns[fDrives[fDrive].device].progress.String()
		: fWarmUpChoices.GetString((BString("calib:") << name).String(), ""));
}


bool
DrivePage::_Running(const BString& device) const
{
	return fRuns.find(device) != fRuns.end();
}


void
DrivePage::_SetCalibrationText(const char* text)
{
	fCalibration->SetText(text);
	const bool running = !fDrives.empty() && _Running(fDrives[fDrive].device);
	if (running && fCalibration->IsHidden())
		fCalibration->Show();
	else if (!running && !fCalibration->IsHidden())
		fCalibration->Hide();
	fSeeCalibration->SetEnabled(!running && text[0] != '\0');
	if (Window() != NULL)
		FitWindowToText(Window(), true);
}


void
DrivePage::_CalibrationProgress(BMessage* message)
{
	const BString device = message->GetString("device", "");
	auto run = fRuns.find(device);
	if (run == fRuns.end())
		return;
	run->second.progress = message->GetString("text", "");
	if (!fDrives.empty() && fDrives[fDrive].device == device)
		_SetCalibrationText(run->second.progress);
}


// takes effect at once, like the settings in Preferences
void
DrivePage::_OptionChanged()
{
	if (fDrives.empty()) {
		BMessage changed(kMsgDriveOptions);
		fOwner.SendMessage(&changed);
		return;
	}
	_StoreWarmUp(fDrives[fDrive].Name(), fWarmUp->Value() == B_CONTROL_ON);
}


void
DrivePage::_StoreWarmUp(const BString& name, bool warmUp)
{
	fWarmUpChoices.RemoveName(name.String());
	fWarmUpChoices.AddBool(name.String(), warmUp);

	BMessage changed(kMsgDriveOptions);
	changed.AddString("drive", name);
	changed.AddBool("warm up", warmUp);
	fOwner.SendMessage(&changed);
}


void
DrivePage::_ShowDrive()
{
	_ShowOptions();
	fLookUp->SetEnabled(!fBusy && !fDrives.empty() && !_Running(fDrives[fDrive].device));
	fName->SetEnabled(!fDrives.empty());
	fName->SetText(fDrives.empty() ? ""
		: fNames.GetString(fDrives[fDrive].Name().String(), ""));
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
	if (ControllerHeldByRip(fDrives[fDrive].device)) {
		(new BAlert("busy", B_TRANSLATE("A rip has this drive's controller to itself, because "
			"it also holds the disk the rip writes to. Wait for it to finish."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	fBusy = true;
	fLookUp->SetEnabled(false);
	_SetState(B_TRANSLATE("Looking up the drive" B_UTF8_ELLIPSIS));
	StartOffsetLookup(fDrives[fDrive], BMessenger(this), kMsgLookedUp);
}


struct DetectJob {
	BString		device;
	BString		name;
	BMessenger	page;
};


static int32
DetectThread(void* data)
{
	DetectJob* job = static_cast<DetectJob*>(data);
	BMessage done(kMsgDetected);
	done.AddString("name", job->name);
	OffsetDetection detection;
	Disc disc;
	if (FindDisc(disc, job->device) != B_OK) {
		detection.note = B_TRANSLATE("Put an audio CD in this drive first.");
	} else {
		ARDisc answer;
		if (FetchAccurateRip(disc.offsets, disc.firstTrack, disc.cddbID, answer) != B_OK)
			detection.note = B_TRANSLATE("AccurateRip couldn't be asked.");
		else
			detection = DetectDriveOffset(job->device, disc.offsets, disc.firstTrack, answer);
	}
	done.AddBool("found", detection.found);
	done.AddInt32("offset", detection.offset);
	done.AddInt32("agreeing", detection.agreeing);
	done.AddInt32("tried", detection.tried);
	done.AddString("note", detection.note);
	ReleaseDrive(job->device);
	job->page.SendMessage(&done);
	delete job;
	return 0;
}


void
DrivePage::_Detect()
{
	if (fBusy || fDrives.empty())
		return;
	const BString device = fDrives[fDrive].device;
	if (ControllerHeldByRip(device)) {
		(new BAlert("busy", B_TRANSLATE("A rip has this drive's controller to itself, because "
			"it also holds the disk the rip writes to. Wait for it to finish."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	if (!ClaimDrive(device)) {
		(new BAlert("busy", B_TRANSLATE("The drive is in use just now. Try again in a moment."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	fBusy = true;
	fLookUp->SetEnabled(false);
	fDetect->SetEnabled(false);
	_SetState(B_TRANSLATE("Reading the disc and comparing it with AccurateRip" B_UTF8_ELLIPSIS));
	DetectJob* job = new DetectJob{ device, fDrives[fDrive].Name(), BMessenger(this) };
	resume_thread(spawn_thread(DetectThread, "detect offset", B_NORMAL_PRIORITY, job));
}


void
DrivePage::_Detected(BMessage* message)
{
	fBusy = false;
	fDetect->SetEnabled(true);
	const BString name = message->GetString("name", "");
	BString text;
	if (message->GetBool("found", false)) {
		const int32 offset = message->GetInt32("offset", 0);
		const int32 agreeing = message->GetInt32("agreeing", 0);
		BString source;
		source.SetToFormat("detected from AccurateRip's records (%d of %d tracks)",
			(int)agreeing, (int)message->GetInt32("tried", 0));
		_Store(name, &offset, source);
		text.SetToFormat(B_TRANSLATE("Found: %+d samples, matched by %d of %d tracks. Applied."),
			(int)offset, (int)agreeing, (int)message->GetInt32("tried", 0));
	} else
		text = message->GetString("note", "");
	_ShowDrive();
	_SetState(text);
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


void
DrivePage::_SpeedChosen(int32 speed)
{
	if (fDrives.empty())
		return;
	BString name = fDrives[fDrive].Name();
	BString key = BString("speed:") << name;
	fWarmUpChoices.RemoveName(key.String());
	if (speed > 0)
		fWarmUpChoices.AddInt32(key.String(), speed);
	BMessage chosen(kMsgDriveSpeed);
	chosen.AddString("drive", name);
	chosen.AddInt32("speed", speed);
	fOwner.SendMessage(&chosen);
}


struct CalibrateJob {
	BString					device;
	BString					drive;		// name and firmware, for the log
	BString					name;		// as the page lists it
	BMessenger				page;
	std::shared_ptr<std::atomic<bool> >	stop;
};


// Haiku can lose track of a disc that was read around its back; this puts it back.
static void
RestoreMount(const BString& device)
{
	auto mounted = [&]() {
		for (const auto& disc : MountedDiscs()) {
			if (disc.first == device)
				return true;
		}
		return false;
	};
	MountAudioCD();
	if (mounted())
		return;
	OpenTray(device.String());
	snooze(6000000);
	if (LoadTray(device.String()) != B_OK)
		return;
	for (int tries = 0; tries < 20 && !DriveHasMedia(device.String()); tries++)
		snooze(2000000);
	MountAudioCD();
}


static int32
CalibrateThread(void* data)
{
	CalibrateJob* job = static_cast<CalibrateJob*>(data);
	bool wasMounted = false;
	for (const auto& disc : MountedDiscs())
		wasMounted = wasMounted || disc.first == job->device;
	CalibrationResult result;
	BMessenger page = job->page;
	status_t status = CalibrateDrive(job->device.String(), [&](const BString& line) {
		BMessage progress(kMsgCalibrateProgress);
		progress.AddString("text", line);
		progress.AddString("device", job->device);
		page.SendMessage(&progress);
	}, *job->stop, result);
	if (status == B_OK) {
		BString steps;
		double chosenAchieved = 0, defaultAchieved = 0;
		int32 defaultStalls = 0;
		for (const SpeedStep& step : result.steps) {
			BString one;
			one.SetToFormat("%d:%.1f/%d%s", (int)step.speed, step.achieved, (int)step.stalls,
				step.clean() ? "" : "!");
			steps << (steps.IsEmpty() ? "" : ",") << one;
			if (step.speed == result.speed)
				chosenAchieved = step.achieved;
			if (step.speed == 0) {
				defaultAchieved = step.achieved;
				defaultStalls = step.stalls;
			}
		}
		BString text;
		std::vector<std::pair<BString, BString>> facts;
		facts.push_back({ BString("drive"), job->drive });
		text << (int)result.speed;
		facts.push_back({ BString("speed chosen"), text });
		text.SetToFormat("%.1f", chosenAchieved);
		facts.push_back({ BString("achieved x"), text });
		text.SetToFormat("%.1f/%d", defaultAchieved, (int)defaultStalls);
		facts.push_back({ BString("default x/stalls"), text });
		text.SetToFormat("%.0f", result.spinUp);
		facts.push_back({ BString("spin-up ms"), text });
		facts.push_back({ BString("cache"), BString(result.cache ? "yes" : "no") });
		facts.push_back({ BString("overread"), BString(result.overread ? "yes" : "no") });
		facts.push_back({ BString("steps (x:achieved/stalls)"), steps });
		LogDriveEvent("calibration", facts);
	}
	if (wasMounted)
		RestoreMount(job->device);
	ReleaseDrive(job->device);
	BMessage done(kMsgCalibrateDone);
	done.AddString("device", job->device);
	done.AddString("name", job->name);
	done.AddInt32("status", status);
	done.AddString("error", result.error);
	done.AddInt32("speed", result.speed);
	done.AddBool("warm up", result.warmUp);
	done.AddString("summary", result.summary);
	page.SendMessage(&done);
	delete job;
	return 0;
}


void
DrivePage::_Calibrate()
{
	if (fDrives.empty())
		return;
	// the drive chosen at the top: Stop if it is being calibrated, else start it. Other drives
	// go on with theirs.
	const BString device = fDrives[fDrive].device;
	auto run = fRuns.find(device);
	if (run != fRuns.end()) {
		*run->second.stop = true;
		return;
	}
	if (fBusy)
		return;
	if (ControllerHeldByRip(device)) {
		(new BAlert("busy", B_TRANSLATE("A rip has this drive's controller to itself, because "
			"it also holds the disk the rip writes to. Wait for it to finish."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	if (!ClaimDrive(device)) {
		(new BAlert("busy", B_TRANSLATE("The drive is in use just now. Try again in a moment."),
			B_TRANSLATE("OK")))->Go(NULL);
		return;
	}
	Run started;
	started.stop = std::make_shared<std::atomic<bool> >(false);
	started.progress = B_TRANSLATE("Starting" B_UTF8_ELLIPSIS);
	fRuns[device] = started;
	BString label = fDrives[fDrive].Name();
	label << ", firmware " << fDrives[fDrive].firmware;
	CalibrateJob* job = new CalibrateJob{ device, label, fDrives[fDrive].Name(), BMessenger(this),
		started.stop };
	resume_thread(spawn_thread(CalibrateThread, "calibrate drive", B_NORMAL_PRIORITY, job));
	_ShowDrive();
}


void
DrivePage::_Calibrated(BMessage* message)
{
	const BString device = message->GetString("device", "");
	const BString name = message->GetString("name", "");
	fRuns.erase(device);
	const bool shown = !fDrives.empty() && fDrives[fDrive].device == device;
	status_t status = message->GetInt32("status", B_ERROR);
	if (status != B_OK) {
		const BString error = message->GetString("error", B_TRANSLATE("Calibration didn't finish."));
		_ShowDrive();
		// a failure on the page goes unseen: say it, unless the user stopped it
		if (error != B_TRANSLATE("Stopped.")) {
			BString text(name);
			text << ":\n" << error;
			(new BAlert("calibration", text, B_TRANSLATE("OK")))->Go(NULL);
		}
		return;
	}
	int32 speed = message->GetInt32("speed", 0);
	BString text = message->GetString("summary", "");
	time_t now = time(NULL);
	char stamp[32];
	strftime(stamp, sizeof(stamp), "%Y-%m-%d", localtime(&now));
	text.Prepend(BString(B_TRANSLATE("Calibrated ")) << stamp << ". ");
	BString key = BString("speed:") << name;
	fWarmUpChoices.RemoveName(key.String());
	if (speed > 0)
		fWarmUpChoices.AddInt32(key.String(), speed);
	key = BString("calib:") << name;
	fWarmUpChoices.RemoveName(key.String());
	fWarmUpChoices.AddString(key.String(), text);
	BMessage chosen(kMsgDriveSpeed);
	chosen.AddString("drive", name);
	chosen.AddInt32("speed", speed);
	chosen.AddString("calibration", text);
	fOwner.SendMessage(&chosen);
	// a drive that was slow to wake gets its warm-up read
	_StoreWarmUp(name, message->GetBool("warm up", false));
	_ShowDrive();
	// a drive with no offset yet gets it looked up too, so one click sets the drive up
	if (shown && !fOffsets.HasInt32(name.String()) && !fBusy)
		_LookUp();
}
