#include "LibraryWindow.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <Directory.h>
#include <Entry.h>
#include <GroupView.h>
#include <GridLayout.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <Screen.h>
#include <ScrollBar.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <Volume.h>
#include <VolumeRoster.h>
#include <fs_info.h>

#include "Setup.h"
#include "WrappedText.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "LibraryWindow"


enum {
	kMsgSelection = 'idxS',
	kMsgAdd = 'idxA',
	kMsgOptional = 'idxO',
	kMsgStopReindex = 'rxSt',
	kMsgReindex = 'rxGo',
	kMsgAttributes = 'atUp',
	kMsgReindexDone = 'rxDn'
};


struct ReindexRequest {
	std::vector<BString>	roots;
	BMessenger				target;
	std::atomic<bool>*		cancel;
};


static int32
ReindexThread(void* data)
{
	ReindexRequest* request = static_cast<ReindexRequest*>(data);
	ReindexResult total;
	for (const BString& root : request->roots) {
		if (*request->cancel)
			break;
		ReindexResult result = Reindex(root, request->target, *request->cancel);
		total.files += result.files;
		total.attributes += result.attributes;
		total.otherType += result.otherType;
		if (total.failed == 0)
			total.firstFailure = result.firstFailure;
		total.failed += result.failed;
	}

	BMessage done(kMsgReindexDone);
	done.AddInt32("files", total.files);
	done.AddInt32("attributes", total.attributes);
	done.AddInt32("other type", total.otherType);
	done.AddInt32("failed", total.failed);
	done.AddString("first failure", total.firstFailure);
	done.AddBool("canceled", *request->cancel);
	request->target.SendMessage(&done);
	delete request;
	return 0;
}


static bool
Confirm(const BString& text, const char* action)
{
	BAlert* alert = new BAlert("confirm", text, B_TRANSLATE("Cancel"), action);
	alert->SetShortcut(0, B_ESCAPE);
	return alert->Go() == 1;
}


static bool
HasMusicIndex(dev_t device)
{
	for (int32 i = 0; i < kMusicIndexCount; i++) {
		if (StateOf(device, kMusicIndexes[i]) == INDEX_PRESENT)
			return true;
	}
	return false;
}


// Shows a layout-managed view as tall as it needs to be, scrolled when the window is shorter.
class ScrollPane : public BView {
public:
	ScrollPane(BView* content)
		:
		BView("pane", B_FRAME_EVENTS),
		fContent(content)
	{
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		AddChild(content);
	}

	virtual void AttachedToWindow() { _Fit(); }
	virtual void FrameResized(float, float) { _Fit(); }

	virtual void GetPreferredSize(float* width, float* height)
	{
		BSize size = fContent->PreferredSize();
		if (width != NULL)
			*width = size.width;
		if (height != NULL)
			*height = size.height;
	}

private:
	void _Fit()
	{
		BLayout* layout = fContent->GetLayout();
		if (layout == NULL)
			return;
		float width = std::max(Bounds().Width(), layout->MinSize().width);
		// a layout with nothing that wraps has no height for width, only a preferred height
		float height = layout->PreferredSize().height;
		if (layout->HasHeightForWidth())
			layout->GetHeightForWidth(width, NULL, NULL, &height);
		float visible = Bounds().Height();
		fContent->MoveTo(0, 0);
		fContent->ResizeTo(width, std::max(height, visible));
		BScrollBar* bar = ScrollBar(B_VERTICAL);
		if (bar != NULL) {
			float range = std::max(0.0f, height - visible);
			bar->SetRange(0, range);
			bar->SetProportion(height > 0 ? std::min(1.0f, visible / height) : 1);
			bar->SetSteps(be_plain_font->Size() * 2, std::max(visible - be_plain_font->Size(), 1.0f));
		}
	}

	BView*	fContent;
};


LibraryWindow::LibraryWindow(const BMessenger& owner, const BStringList& skipped)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Indexes and Attributes"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE),
	fOwner(owner),
	fSkipped(skipped),
	fThread(-1),
	fCancel(false)
{
	fDriveList = new BGroupView(B_VERTICAL, 0);
	fStatus = new BStringView("status", "");
	fStatus->SetTruncation(B_TRUNCATE_MIDDLE);
	fStatus->SetExplicitMinSize(BSize(be_plain_font->Size() * 36, B_SIZE_UNSET));
	fStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fAdd = new BButton("add", B_TRANSLATE("Add indexes" B_UTF8_ELLIPSIS),
		new BMessage(kMsgAdd));
	fReindex = new BButton("reindex", B_TRANSLATE("Re-index checked drives" B_UTF8_ELLIPSIS),
		new BMessage(kMsgReindex));
	fStop = new BButton("stop", B_TRANSLATE("Stop"), new BMessage(kMsgStopReindex));

	BString standard;
	BGridLayout* grid = new BGridLayout(B_USE_DEFAULT_SPACING, 0);
	BView* optional = new BView("optional", 0);
	optional->SetLayout(grid);
	int32 optionalCount = 0;
	for (int32 i = 0; i < kMusicIndexCount; i++)
		optionalCount += kMusicIndexes[i].standard ? 0 : 1;
	// two columns, read down the first and then the second
	const int32 rows = (optionalCount + 1) / 2;
	// the long MusicBrainz names go at the top of the second column
	std::vector<BCheckBox*> plain;
	std::vector<BCheckBox*> long_;
	const float rowHeight = ceilf(be_plain_font->Size() * 1.2f);
	for (int32 i = 0; i < kMusicIndexCount; i++) {
		fOptional[i] = NULL;
		fPresent[i] = false;
		if (kMusicIndexes[i].standard) {
			if (kMusicIndexes[i].twin)
				continue;
			if (!standard.IsEmpty())
				standard << ", ";
			standard << strchr(kMusicIndexes[i].attribute, ':') + 1;
			continue;
		}
		fOptional[i] = new BCheckBox(kMusicIndexes[i].attribute,
			IndexLabel(kMusicIndexes[i].attribute), new BMessage(kMsgOptional));
		fOptional[i]->SetToolTip(kMusicIndexes[i].attribute);
		// the ones about how files were ripped are what the Queries menu searches
		if (strncmp(kMusicIndexes[i].attribute, "Rip:", 4) == 0)
			fOptional[i]->SetValue(B_CONTROL_ON);
		// no taller than its text needs, to keep the long list short
		fOptional[i]->SetExplicitMinSize(BSize(B_SIZE_UNSET, rowHeight));
		fOptional[i]->SetExplicitMaxSize(BSize(B_SIZE_UNSET, rowHeight));
		fOptional[i]->SetExplicitPreferredSize(BSize(B_SIZE_UNSET, rowHeight));
		(strncmp(kMusicIndexes[i].attribute, "MusicBrainz:", 12) == 0 ? long_ : plain)
			.push_back(fOptional[i]);
	}
	std::vector<BCheckBox*> order;
	for (size_t i = 0; i < plain.size() && (int32)i < rows; i++)
		order.push_back(plain[i]);
	order.insert(order.end(), long_.begin(), long_.end());
	for (size_t i = rows; i < plain.size(); i++)
		order.push_back(plain[i]);
	for (size_t i = 0; i < order.size(); i++)
		grid->AddView(order[i], i / rows, i % rows);
	standard.Prepend(BString(B_TRANSLATE("Haiku's default indexes:")) << " ");

	BStringView* drivesTitle = new BStringView(NULL, B_TRANSLATE("Drives"));
	drivesTitle->SetFont(be_bold_font);
	fAttributeState = new BStringView("attribute state", "");
	fAttributeButton = new BButton("attributes", B_TRANSLATE("Add attributes" B_UTF8_ELLIPSIS),
		new BMessage(kMsgAttributes));

	auto title = [](const char* text) {
		BStringView* view = new BStringView(NULL, text);
		view->SetFont(be_bold_font);
		return view;
	};
	auto note = [](const char* text) {
		return new WrappedText(text);
	};

	// the list of optional indexes is the part that grows, so it is what scrolls
	optional->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	BScrollView* optionalScroll = new BScrollView("optional scroll", new ScrollPane(optional), 0,
		false, true, B_NO_BORDER);
	optionalScroll->SetExplicitMinSize(BSize(optional->GetLayout()->MinSize().width
		+ B_V_SCROLL_BAR_WIDTH, be_plain_font->Size() * 8));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_HALF_ITEM_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(title(B_TRANSLATE("Attributes")))
		.AddGroup(B_VERTICAL, 0)
			.Add(note(B_TRANSLATE("Attributes are details Tracker can show as columns, including "
				"details about each rip. Choose them from a Tracker window's Attributes "
				"menu.")))
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fAttributeState)
			.AddGlue()
			.Add(fAttributeButton)
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(title(B_TRANSLATE("Indexes")))
		.Add(note(B_TRANSLATE("These let searches find music. Each drive has its own.")))
		.Add(fDriveList)
		.AddStrut(B_USE_SMALL_SPACING)
		.Add(note(standard))
		.Add(note(B_TRANSLATE("Optional (recommended):")))
		.Add(optionalScroll)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(fAdd)
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(title(B_TRANSLATE("Re-index existing files")))
		.AddGroup(B_VERTICAL, 0)
			.Add(note(B_TRANSLATE("Only needed for music that was on a drive before its index "
				"was added. New rips are indexed automatically.")))
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fReindex)
			.AddGlue()
			.Add(fStop)
		.End()
		.Add(fStatus);

	_FillDrives();
	FitWindowToText(this);
	// taller than the screen: leave room for the title bar and the Deskbar
	BScreen screen(this);
	float room = screen.Frame().Height() - 120;
	if (Bounds().Height() > room)
		ResizeTo(Bounds().Width(), room);
	CenterOnScreen();
}


void
LibraryWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgLibraryShow:
			Activate();
			if (fThread < 0)
				_FillDrives();
			break;

		case kMsgSelection:
			_RememberChoices();
			_ShowStatus();
			break;

		case kMsgOptional:
			// only what the button would do changes; the boxes keep what was just chosen
			_UpdateControls();
			break;

		case kMsgAdd:
			_AddIndexes();
			break;

		case kMsgAttributes:
			_UpdateAttributes();
			break;

		case kMsgReindex:
			_ReindexChecked();
			break;

		case kMsgStopReindex:
			fCancel = true;
			break;

		case kMsgReindexProgress:
		{
			BString text;
			text.SetToFormat(B_TRANSLATE("Re-indexing: %d files on this drive so far"),
				(int)message->GetInt32("files", 0));
			if (fThread >= 0)
				fStatus->SetText(text);
			break;
		}

		case kMsgReindexDone:
			_Finished(message);
			break;

		default:
			BWindow::MessageReceived(message);
	}
}


bool
LibraryWindow::QuitRequested()
{
	if (fThread >= 0) {
		// finishes the current file first
		fCancel = true;
		status_t result;
		wait_for_thread(fThread, &result);
		fThread = -1;
	}
	return true;
}


void
LibraryWindow::_FillDrives()
{
	while (BView* child = fDriveList->ChildAt(0)) {
		child->RemoveSelf();
		delete child;
	}
	fDrives.clear();

	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		fs_info info;
		// Haiku's package mounts and audio CDs aren't places to keep music
		if (!volume.IsPersistent() || fs_stat_dev(volume.Device(), &info) != 0
			|| strcmp(info.fsh_name, "packagefs") == 0 || strcmp(info.fsh_name, "cdda") == 0)
			continue;
		char name[B_FILE_NAME_LENGTH] = "";
		volume.GetName(name);
		bool supported = VolumeSupportsQueries(volume.Device());

		Drive drive = { volume.Device(), name,
			new BCheckBox(name, name, new BMessage(kMsgSelection)), new BStringView(NULL, "") };
		drive.box->SetValue(supported && !fSkipped.HasString(name));
		drive.box->SetEnabled(supported);
		drive.box->SetTarget(this);

		BView* row = new BGroupView(B_HORIZONTAL);
		BLayoutBuilder::Group<>((BGroupLayout*)row->GetLayout())
			.Add(drive.box)
			.AddGlue()
			.Add(drive.state);
		fDriveList->AddChild(row);
		fDrives.push_back(drive);
	}
	_ShowStatus();
}


void
LibraryWindow::_ShowStatus()
{
	for (const Drive& drive : fDrives) {
		if (!VolumeSupportsQueries(drive.device)) {
			drive.state->SetText(B_TRANSLATE("Can't be indexed (read-only or not BFS)"));
			continue;
		}
		int32 otherType = 0;
		int32 optional = 0;
		for (int32 i = 0; i < kMusicIndexCount; i++) {
			IndexState state = StateOf(drive.device, kMusicIndexes[i]);
			if (state == INDEX_OTHER_TYPE)
				otherType++;
			if (!kMusicIndexes[i].standard && state == INDEX_MISSING)
				optional++;
		}
		int32 standard = MissingStandardIndexes(drive.device).size();
		BString text;
		if (standard == 0)
			text = B_TRANSLATE("Standard indexes present");
		else
			text.SetToFormat(B_TRANSLATE("Standard indexes missing: %d"), (int)standard);
		BString more;
		if (optional == 0)
			more = B_TRANSLATE("Optional indexes present");
		else
			more.SetToFormat(B_TRANSLATE("Optional indexes missing: %d"), (int)optional);
		text << " · " << more;
		if (otherType > 0) {
			more.SetToFormat(B_TRANSLATE("Different type: %d"), (int)otherType);
			text << " · " << more;
		}
		drive.state->SetText(text);
	}

	_ShowOptional();
	_UpdateControls();
}


// An index every checked drive already has shows as checked, so it doesn't
// look like something still to be done.
void
LibraryWindow::_ShowOptional()
{
	std::vector<dev_t> checked = _CheckedDrives();
	for (int32 i = 0; i < kMusicIndexCount; i++) {
		if (fOptional[i] == NULL)
			continue;
		bool present = !checked.empty();
		for (dev_t device : checked)
			present = present && StateOf(device, kMusicIndexes[i]) != INDEX_MISSING;
		if (present)
			fOptional[i]->SetValue(B_CONTROL_ON);
		else if (fPresent[i])
			fOptional[i]->SetValue(B_CONTROL_OFF);
		fPresent[i] = present;
	}
}


std::vector<dev_t>
LibraryWindow::_CheckedDrives() const
{
	std::vector<dev_t> checked;
	for (const Drive& drive : fDrives) {
		if (drive.box->IsEnabled() && drive.box->Value() != 0)
			checked.push_back(drive.device);
	}
	return checked;
}


void
LibraryWindow::_RememberChoices()
{
	for (const Drive& drive : fDrives) {
		if (!drive.box->IsEnabled())
			continue;
		fSkipped.Remove(drive.name);
		if (drive.box->Value() == 0)
			fSkipped.Add(drive.name);
	}
	BMessage message(kMsgLibrarySkipped);
	for (int32 i = 0; i < fSkipped.CountStrings(); i++)
		message.AddString("skip", fSkipped.StringAt(i));
	fOwner.SendMessage(&message);
}


void
LibraryWindow::_UpdateControls()
{
	bool idle = fThread < 0;

	// each button says whether it would add everything or just the rest
	AttributeStatus attributes;
	bool readable = CheckAttributes(attributes) == B_OK;
	bool changes = readable && (attributes.missing > 0 || attributes.different > 0);
	if (!readable) {
		fAttributeState->SetText(B_TRANSLATE("Couldn't read Haiku's audio file type."));
		fAttributeButton->SetLabel(B_TRANSLATE("Add attributes" B_UTF8_ELLIPSIS));
	} else if (!changes) {
		fAttributeState->SetText(B_TRANSLATE("All added."));
		fAttributeButton->SetLabel(B_TRANSLATE("Attributes up to date"));
	} else if (attributes.current == 0 && attributes.different == 0) {
		fAttributeState->SetText(B_TRANSLATE("Not added yet."));
		fAttributeButton->SetLabel(B_TRANSLATE("Add attributes" B_UTF8_ELLIPSIS));
	} else {
		BString text;
		text.SetToFormat(B_TRANSLATE("To add: %d, to change: %d."), (int)attributes.missing,
			(int)attributes.different);
		fAttributeState->SetText(text);
		fAttributeButton->SetLabel(B_TRANSLATE("Update attributes" B_UTF8_ELLIPSIS));
	}
	fAttributeButton->SetEnabled(idle && changes);

	int32 missing = 0;
	int32 present = 0;
	int32 removals = 0;
	bool indexed = false;
	for (dev_t device : _CheckedDrives()) {
		for (int32 i = 0; i < kMusicIndexCount; i++) {
			IndexState state = StateOf(device, kMusicIndexes[i]);
			if (!_Wanted(i)) {
				if (state == INDEX_PRESENT)
					removals++;
				continue;
			}
			if (state == INDEX_MISSING)
				missing++;
			else
				present++;
		}
		indexed = indexed || HasMusicIndex(device);
	}
	if (_CheckedDrives().empty())
		fAdd->SetLabel(B_TRANSLATE("Add indexes" B_UTF8_ELLIPSIS));
	else if (missing == 0 && removals == 0)
		fAdd->SetLabel(B_TRANSLATE("Indexes up to date"));
	else if (present == 0 && removals == 0)
		fAdd->SetLabel(B_TRANSLATE("Add indexes" B_UTF8_ELLIPSIS));
	else
		fAdd->SetLabel(B_TRANSLATE("Update indexes" B_UTF8_ELLIPSIS));
	fAdd->SetEnabled(idle && (missing > 0 || removals > 0));

	for (const Drive& drive : fDrives)
		drive.box->SetEnabled(idle && VolumeSupportsQueries(drive.device));
	for (int32 i = 0; i < kMusicIndexCount; i++) {
		if (fOptional[i] != NULL)
			fOptional[i]->SetEnabled(idle);
	}
	fReindex->SetEnabled(idle && indexed);
	fStop->SetEnabled(!idle);
}


void
LibraryWindow::_UpdateAttributes()
{
	AttributeStatus attributes;
	if (fThread >= 0 || CheckAttributes(attributes) != B_OK
		|| (attributes.missing == 0 && attributes.different == 0))
		return;

	BString text(B_TRANSLATE("Change Haiku's audio file type? Other attributes listed there "
		"are kept."));
	if (attributes.missing > 0)
		text << "\n\n" << B_TRANSLATE("Add:") << " " << attributes.missingNames;
	if (attributes.different > 0) {
		text << "\n\n" << B_TRANSLATE("Change the name or type of:") << " "
			<< attributes.differentNames;
	}
	if (!Confirm(text, B_TRANSLATE("OK")))
		return;

	status_t status = RegisterAttributes();
	if (status == B_OK)
		fStatus->SetText(B_TRANSLATE("Attributes saved."));
	else {
		BString failure(B_TRANSLATE("The attributes couldn't be saved: "));
		fStatus->SetText(failure << strerror(status));
	}
	_ShowStatus();
}


// Whether the choices ask for this index: always for a standard one, by its box for an
// optional one, and for a twin as for the index it follows.
bool
LibraryWindow::_Wanted(int32 i) const
{
	const MusicIndex* index = &kMusicIndexes[i];
	const MusicIndex* primary = PrimaryOf(*index);
	if (primary != NULL)
		index = primary;
	if (index->standard)
		return true;
	int32 position = index - kMusicIndexes;
	return fOptional[position] == NULL || fOptional[position]->Value() != 0;
}


void
LibraryWindow::_AddIndexes()
{
	if (fThread >= 0)
		return;

	std::vector<std::pair<dev_t, const MusicIndex*>> wanted;
	std::vector<std::pair<dev_t, const MusicIndex*>> unwanted;
	BString list;
	BString removeList;
	for (const Drive& drive : fDrives) {
		if (!drive.box->IsEnabled() || drive.box->Value() == 0)
			continue;
		BString names;
		BString removed;
		for (int32 i = 0; i < kMusicIndexCount; i++) {
			const MusicIndex& index = kMusicIndexes[i];
			IndexState state = StateOf(drive.device, index);
			if (!_Wanted(i)) {
				if (state == INDEX_PRESENT) {
					unwanted.push_back({ drive.device, &index });
					if (!removed.IsEmpty())
						removed << ", ";
					removed << index.attribute;
				}
				continue;
			}
			if (state != INDEX_MISSING)
				continue;
			wanted.push_back({ drive.device, &index });
			if (!names.IsEmpty())
				names << ", ";
			names << index.attribute;
		}
		if (!names.IsEmpty())
			list << "\n\n" << drive.name << ": " << names;
		if (!removed.IsEmpty())
			removeList << "\n\n" << drive.name << ": " << removed;
	}
	if (wanted.empty() && unwanted.empty())
		return;

	BString text;
	if (!wanted.empty())
		text << B_TRANSLATE("Add these indexes?") << list;
	if (!unwanted.empty()) {
		if (!text.IsEmpty())
			text << "\n\n";
		text << B_TRANSLATE("Remove these indexes?") << removeList << "\n\n"
			<< B_TRANSLATE("Searches on them stop finding music, including the Rip queries "
			"in the Library menu, and other apps that use them. No file is changed.");
	}
	if (!Confirm(text, unwanted.empty() ? B_TRANSLATE("Add")
			: wanted.empty() ? B_TRANSLATE("Remove") : B_TRANSLATE("Update")))
		return;

	int32 removedCount = 0;
	status_t failure = B_OK;
	for (const auto& entry : unwanted) {
		status_t status = RemoveIndex(entry.first, *entry.second);
		if (status != B_OK)
			failure = status;
		else
			removedCount++;
	}
	int32 added = 0;
	std::vector<dev_t> changed;
	for (const auto& entry : wanted) {
		status_t status = AddIndex(entry.first, *entry.second);
		if (status != B_OK) {
			failure = status;
			continue;
		}
		added++;
		if (changed.empty() || changed.back() != entry.first)
			changed.push_back(entry.first);
	}
	BString result;
	result.SetToFormat(B_TRANSLATE("Indexes added: %d, removed: %d."), (int)added,
		(int)removedCount);
	if (failure != B_OK)
		result << " " << strerror(failure);
	fStatus->SetText(result);
	_ShowStatus();

	// the moment re-indexing matters, so offer it rather than rely on the user
	if (!changed.empty()) {
		BAlert* alert = new BAlert("existing", B_TRANSLATE("Music already on these drives "
			"won't be found by the new indexes until it's re-indexed. Re-index now?\n\n"
			"Each matching attribute on the drives is briefly changed and then restored."),
			B_TRANSLATE("Later"), B_TRANSLATE("Re-index"));
		alert->SetShortcut(0, B_ESCAPE);
		if (alert->Go() == 1)
			_Reindex(changed);
	}
}


void
LibraryWindow::_ReindexChecked()
{
	if (fThread >= 0)
		return;

	std::vector<dev_t> devices;
	BString names;
	for (const Drive& drive : fDrives) {
		if (drive.box->IsEnabled() && drive.box->Value() != 0 && HasMusicIndex(drive.device)) {
			devices.push_back(drive.device);
			names << "\n    " << drive.name;
		}
	}
	if (devices.empty())
		return;

	BString text(B_TRANSLATE("Re-index these whole drives, including any system drive?"));
	text << names << "\n\n" << B_TRANSLATE("Every matching music attribute is briefly "
		"changed and then restored, wherever it is on the drive. The audio isn't touched.");
	if (Confirm(text, B_TRANSLATE("Re-index")))
		_Reindex(devices);
}


void
LibraryWindow::_Reindex(const std::vector<dev_t>& devices)
{
	std::vector<BString> roots;
	for (dev_t device : devices) {
		BDirectory root;
		if (BVolume(device).GetRootDirectory(&root) != B_OK)
			continue;
		BPath path(&root, ".");
		roots.push_back(path.Path());
	}
	if (roots.empty())
		return;

	fCancel = false;
	fStatus->SetText(B_TRANSLATE("Re-indexing" B_UTF8_ELLIPSIS));
	ReindexRequest* request = new ReindexRequest{ roots, BMessenger(this), &fCancel };
	fThread = spawn_thread(ReindexThread, "reindex", B_LOW_PRIORITY, request);
	resume_thread(fThread);
	_UpdateControls();
}


void
LibraryWindow::_Finished(BMessage* message)
{
	fThread = -1;
	BString text;
	text.SetToFormat(B_TRANSLATE("Files checked: %d. Attributes indexed: %d."),
		(int)message->GetInt32("files", 0), (int)message->GetInt32("attributes", 0));
	if (message->GetBool("canceled", false))
		text.Prepend(BString(B_TRANSLATE("Stopped.")) << " ");
	fStatus->SetText(text);
	fStatus->SetToolTip(text.String());
	_UpdateControls();

	int32 other = message->GetInt32("other type", 0);
	int32 failed = message->GetInt32("failed", 0);
	if (other > 0 || failed > 0) {
		BString report(text);
		if (other > 0) {
			BString line;
			line.SetToFormat(B_TRANSLATE("Skipped because their type differs from the "
				"index: %d."), (int)other);
			report << "\n" << line;
		}
		if (failed > 0) {
			BString line;
			line.SetToFormat(B_TRANSLATE("Failed: %d. Check this one first:"), (int)failed);
			report << "\n" << line << "\n" << message->GetString("first failure", "");
		}
		(new BAlert("report", report, B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go(NULL);
	}
}
