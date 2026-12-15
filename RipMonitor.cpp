#include "RipMonitor.h"

#include <Archivable.h>
#include <Autolock.h>
#include <Catalog.h>
#include <Deskbar.h>
#include <Dragger.h>
#include <Locker.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <StringView.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <Screen.h>
#include <View.h>

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "RipMonitor"


static float
MonitorMargin()
{
	return be_plain_font->Size() * 0.8f;
}


static float
MonitorRowHeight()
{
	font_height height;
	be_plain_font->GetHeight(&height);
	return ceilf(height.ascent + height.descent) * 3.15f;
}


BSize
MonitorSize(size_t rowCount, float width)
{
	return BSize(width, MonitorRowHeight() * (rowCount + 1) + be_plain_font->Size());
}


static const char*
MonitorStateText(MonitorState state)
{
	switch (state) {
		case MONITOR_NO_DISC:	return B_TRANSLATE("No disc");
		case MONITOR_READY:		return B_TRANSLATE("Ready");
		case MONITOR_RIPPING:	return B_TRANSLATE("Ripping");
		case MONITOR_QUEUED:	return B_TRANSLATE("Waiting its turn");
		case MONITOR_DONE:		return B_TRANSLATE("Done");
		case MONITOR_PROBLEMS:	return B_TRANSLATE("Done, with problems");
		case MONITOR_TRAY_OPEN:	return B_TRANSLATE("Tray open");
		case MONITOR_STALLED:	return B_TRANSLATE("Not responding");
	}
	return "";
}


void
DrawMonitorRows(BView* v, const std::vector<MonitorRow>& rows, const MonitorLook& look)
{
	BRect bounds = v->Bounds();
	float em = be_plain_font->Size();
	float margin = MonitorMargin();
	float row = MonitorRowHeight();
	font_height height;
	be_plain_font->GetHeight(&height);
	float line = ceilf(height.ascent + height.descent);

	// the name and album on the left; on the right a bar with its figures under it
	const float nameWidth = em * 11;
	const float left = margin;
	const float barLeft = left + nameWidth + em;
	const float barWidth = std::max(em * 8, (bounds.Width() - barLeft - margin) / 2);
	const float textLeft = barLeft;

	if (look.alpha) {
		v->SetDrawingMode(B_OP_ALPHA);
		v->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	}
	auto text = [&](const BString& string, BPoint at, rgb_color color, const BFont* font) {
		v->SetFont(font);
		if (look.shadow) {
			v->SetHighColor(look.shadowColor);
			v->DrawString(string, BPoint(at.x + 1, at.y + 1));
		}
		v->SetHighColor(color);
		v->DrawString(string, at);
	};
	auto drawBar = [&](BRect bar, float fraction, rgb_color fill) {
		v->SetHighColor(look.track);
		v->FillRect(bar);
		BRect filled = bar;
		filled.right = bar.left + bar.Width() * fraction;
		v->SetHighColor(fill);
		v->FillRect(filled);
		v->SetHighColor(look.border);
		v->StrokeRect(bar);
	};
	auto centered = [&](const BString& string, BRect bar) {
		text(string, BPoint(bar.left + (bar.Width() - v->StringWidth(string)) / 2,
			bar.top + line), look.text, be_plain_font);
	};

	double totalRead = 0;
	int32 totalEncoders = 0, finished = 0, total = 0, ripping = 0;
	float weighted = 0, weights = 0;

	for (size_t i = 0; i < rows.size(); i++) {
		const MonitorRow& r = rows[i];
		float top = margin + row * i;

		BString name(r.name);
		be_bold_font->TruncateString(&name, B_TRUNCATE_END, nameWidth);
		text(name, BPoint(left, top + line), look.text, be_bold_font);
		BString album(r.album.IsEmpty() ? BString(MonitorStateText(r.state)) : r.album);
		be_plain_font->TruncateString(&album, B_TRUNCATE_END, nameWidth);
		text(album, BPoint(left, top + line * 2), look.dim, be_plain_font);

		BRect bar(barLeft, top + line * 0.25f, barLeft + barWidth, top + line * 1.3f);
		float fraction = std::min(1.0f, std::max(0.0f, r.progress));
		if (r.state == MONITOR_DONE || r.state == MONITOR_PROBLEMS)
			fraction = 1;
		rgb_color fill = ui_color(B_STATUS_BAR_COLOR);
		if (r.state == MONITOR_DONE)
			fill = make_color(70, 160, 70);
		else if (r.state == MONITOR_PROBLEMS)
			fill = make_color(225, 160, 40);
		else if (r.state == MONITOR_STALLED)
			fill = make_color(210, 70, 60);
		else if (r.state != MONITOR_RIPPING)
			fill = look.dim;
		drawBar(bar, fraction, fill);
		BString percent;
		if (r.state == MONITOR_RIPPING)
			percent.SetToFormat("%d%%", (int)(fraction * 100));
		else if (r.state == MONITOR_STALLED)
			percent.SetToFormat("%d%%  %s", (int)(fraction * 100), MonitorStateText(r.state));
		else
			percent = MonitorStateText(r.state);
		centered(percent, bar);

		BString numbers;
		if (r.state == MONITOR_RIPPING) {
			BString part;
			if (r.readX > 0) {
				part.SetToFormat(B_TRANSLATE("Disc %.1f×"), r.readX);
				numbers << part;
			}
			if (r.encodeX > 0) {
				part.SetToFormat(B_TRANSLATE("Encode %.0f×"), r.encodeX);
				numbers << (numbers.IsEmpty() ? "" : "  ·  ") << part;
			}
			part.SetToFormat(B_TRANSLATE("%d encoding"), (int)r.encoders);
			numbers << (numbers.IsEmpty() ? "" : "  ·  ") << part;
		}
		text(numbers, BPoint(textLeft, top + line * 2.1f), look.text, be_plain_font);
		BString timing;
		int32 seconds = r.elapsed / 1000000;
		timing.SetToFormat("%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
		if (r.state == MONITOR_RIPPING && fraction > 0.02f) {
			int32 remaining = (int32)(seconds * (1 - fraction) / fraction);
			BString more;
			more.SetToFormat(B_TRANSLATE("  ·  about %d:%02d left"), (int)(remaining / 60),
				(int)(remaining % 60));
			timing << more;
		}
		if (r.total > 0) {
			BString tracks;
			tracks.SetToFormat(B_TRANSLATE("  ·  %d of %d tracks"), (int)r.finished,
				(int)r.total);
			timing << tracks;
		}
		if (r.state == MONITOR_RIPPING || r.state == MONITOR_DONE
				|| r.state == MONITOR_PROBLEMS)
			text(timing, BPoint(textLeft, top + line * 2.95f), look.dim, be_plain_font);

		if (r.state == MONITOR_RIPPING || r.state == MONITOR_STALLED) {
			totalRead += r.readX;
			totalEncoders += r.encoders;
			ripping++;
		}
		finished += r.finished;
		total += r.total;
		if (r.total > 0) {
			weighted += fraction * r.total;
			weights += r.total;
		}
	}

	// the totals
	float top = margin + row * rows.size();
	v->SetHighColor(look.border);
	v->StrokeLine(BPoint(left, top - row * 0.1f), BPoint(bounds.right - margin, top - row * 0.1f));
	text(B_TRANSLATE("All drives"), BPoint(left, top + line), look.text, be_bold_font);
	BString count;
	count.SetToFormat(B_TRANSLATE("%d ripping"), (int)ripping);
	text(count, BPoint(left, top + line * 2), look.dim, be_plain_font);
	BRect bar(barLeft, top + line * 0.25f, barLeft + barWidth, top + line * 1.3f);
	float all = weights > 0 ? weighted / weights : 0;
	drawBar(bar, all, ui_color(B_STATUS_BAR_COLOR));
	BString percent;
	percent.SetToFormat("%d%%", (int)(all * 100));
	centered(percent, bar);
	BString sums;
	double mib = totalRead * 44100 * 4 / (1024 * 1024);
	sums.SetToFormat(B_TRANSLATE("Disc %.1f× together (%.1f MiB/s)  ·  %d encoding"),
		totalRead, mib, (int)totalEncoders);
	text(sums, BPoint(textLeft, top + line * 2.1f), look.text, be_plain_font);
	BString tracks;
	tracks.SetToFormat(B_TRANSLATE("%d of %d tracks done"), (int)finished, (int)total);
	text(tracks, BPoint(textLeft, top + line * 2.95f), look.dim, be_plain_font);
}


static MonitorLook
PanelLook()
{
	MonitorLook look;
	look.text = ui_color(B_PANEL_TEXT_COLOR);
	look.dim = tint_color(look.text, B_DISABLED_LABEL_TINT);
	look.track = tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), B_DARKEN_1_TINT);
	look.border = ui_color(B_PANEL_TEXT_COLOR);
	return look;
}


// ---- the desktop widget

static const char* const kSignature = "application/x-vnd.OJDorson-CDMasher";
static const char* const kWidgetName = "CDMasherMonitor";

static BLocker sWidgetLock("monitor widgets");
static std::vector<BMessenger> sWidgets;


void
MonitorWidgetRegister(const BMessenger& widget)
{
	BAutolock lock(sWidgetLock);
	for (const BMessenger& known : sWidgets) {
		if (known == widget)
			return;
	}
	sWidgets.push_back(widget);
}


bool
MonitorWidgetsExist()
{
	BAutolock lock(sWidgetLock);
	return !sWidgets.empty();
}


void
MonitorWidgetPush(const std::vector<MonitorRow>& rows)
{
	BMessage message(kMsgMonitorWidgetRows);
	for (const MonitorRow& r : rows) {
		BMessage one;
		one.AddString("device", r.device);
		one.AddString("name", r.name);
		one.AddString("album", r.album);
		one.AddInt32("state", r.state);
		one.AddFloat("progress", r.progress);
		one.AddDouble("read", r.readX);
		one.AddDouble("encode", r.encodeX);
		one.AddInt32("encoders", r.encoders);
		one.AddInt64("elapsed", r.elapsed);
		one.AddInt32("finished", r.finished);
		one.AddInt32("total", r.total);
		message.AddMessage("row", &one);
	}
	BAutolock lock(sWidgetLock);
	for (size_t i = 0; i < sWidgets.size();) {
		if (sWidgets[i].SendMessage(&message, (BHandler*)NULL, 200000) != B_OK)
			sWidgets.erase(sWidgets.begin() + i);
		else
			i++;
	}
}


enum { WIDGET_LIGHT = 0, WIDGET_DARK, WIDGET_PANEL };


class _EXPORT MonitorWidget : public BView {
public:
	// in the monitor window it is drawn on the panel; its handle drags a copy out to the desktop
	MonitorWidget(BRect frame, const BMessenger* windowTarget = NULL)
		:
		BView(frame, kWidgetName, B_FOLLOW_NONE, B_WILL_DRAW | B_PULSE_NEEDED),
		fWindowed(windowTarget != NULL)
	{
		if (windowTarget != NULL) {
			fTarget = *windowTarget;
			fStyle = WIDGET_PANEL;
		}
		SetViewColor(B_TRANSPARENT_COLOR);
		BRect handle(0, 0, 6, 6);
		handle.OffsetTo(frame.Width() - 7, frame.Height() - 7);
		AddChild(new BDragger(handle, this, B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM));
	}

	MonitorWidget(BMessage* archive)
		:
		BView(archive),
		fStyle(archive->GetInt32("style", WIDGET_LIGHT))
	{
		SetViewColor(B_TRANSPARENT_COLOR);
	}

	static BArchivable* Instantiate(BMessage* archive);

	virtual status_t Archive(BMessage* archive, bool deep = true) const
	{
		status_t status = BView::Archive(archive, deep);
		if (status == B_OK)
			status = archive->AddString("add_on", kSignature);
		if (status == B_OK)
			status = archive->AddInt32("style", fWindowed ? (int32)WIDGET_LIGHT : fStyle);
		return status;
	}

	virtual void AttachedToWindow()
	{
		BView::AttachedToWindow();
		if (!fWindowed)
			_Register();
	}

	void SetRows(const std::vector<MonitorRow>& rows)
	{
		fRows = rows;
		// the widget is as tall as its rows
		BSize size = MonitorSize(fRows.size(), Bounds().Width() + 1);
		if (fabsf(size.height - (Bounds().Height() + 1)) > 1) {
			ResizeTo(size.width - 1, size.height - 1);
			if (fWindowed && Window() != NULL)
				Window()->ResizeTo(size.width - 1, size.height - 1);
		}
		Invalidate();
	}

	virtual void Pulse()
	{
		if (system_time() - fHeard <= 4000000)
			return;
		if (!BMessenger(kSignature).IsValid()) {
			// the app has quit: nothing is loaded or ripping any more
			bool changed = false;
			for (MonitorRow& row : fRows) {
				if (row.state != MONITOR_NO_DISC || !row.album.IsEmpty()) {
					row.state = MONITOR_NO_DISC;
					row.album = "";
					row.progress = 0;
					changed = true;
				}
			}
			if (changed)
				Invalidate();
		} else {
			// the app may have been started (or restarted) since
			_Register();
		}
	}

	virtual void Draw(BRect updateRect)
	{
		MonitorLook look;
		if (fStyle == WIDGET_PANEL) {
			SetHighUIColor(B_PANEL_BACKGROUND_COLOR);
			FillRect(Bounds());
			look = PanelLook();
		} else {
			look.alpha = true;
			look.shadow = true;
			if (fStyle == WIDGET_LIGHT) {
				look.text = make_color(255, 255, 255);
				look.dim = make_color(225, 225, 225);
				look.shadowColor = make_color(0, 0, 0, 160);
				look.track = make_color(0, 0, 0, 90);
				look.border = make_color(255, 255, 255, 200);
			} else {
				look.text = make_color(0, 0, 0);
				look.dim = make_color(45, 45, 45);
				look.shadowColor = make_color(255, 255, 255, 160);
				look.track = make_color(255, 255, 255, 90);
				look.border = make_color(0, 0, 0, 200);
			}
		}
		DrawMonitorRows(this, fRows, look);
	}

	virtual void MouseDown(BPoint where)
	{
		uint32 buttons = 0;
		Window()->CurrentMessage()->FindInt32("buttons", (int32*)&buttons);
		if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
			if (fWindowed) {
				// in the window a click picks that drive's tab
				int32 index = (int32)((where.y - MonitorMargin()) / MonitorRowHeight());
				if (index >= 0 && index < (int32)fRows.size()) {
					BMessage pick(kMsgMonitorPick);
					pick.AddString("device", fRows[index].device);
					fTarget.SendMessage(&pick);
				}
			} else
				_Action("show");
			return;
		}
		if (fWindowed)
			return;
		BPopUpMenu* menu = new BPopUpMenu("monitor", false, false);
		menu->SetAsyncAutoDestruct(true);
		auto add = [&](const char* label, const char* action) {
			BMessage* message = new BMessage(kMsgMonitorWidgetAction);
			message->AddString("action", action);
			BMenuItem* item = new BMenuItem(label, message);
			item->SetTarget(this);
			menu->AddItem(item);
		};
		add("Show CD Masher", "show");
		menu->AddSeparatorItem();
		add("Light text", "style0");
		add("Dark text", "style1");
		add("Panel background", "style2");
		menu->AddSeparatorItem();
		add("Show or hide drag handle", "handle");
		add("Remove from the desktop", "remove");
		menu->Go(ConvertToScreen(where), true, false, true);
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kMsgMonitorWidgetRows:
			{
				fHeard = system_time();
				fRows.clear();
				BMessage one;
				for (int32 i = 0; message->FindMessage("row", i, &one) == B_OK; i++) {
					MonitorRow row;
					row.device = one.GetString("device", "");
					row.name = one.GetString("name", "");
					row.album = one.GetString("album", "");
					row.state = (MonitorState)one.GetInt32("state", MONITOR_NO_DISC);
					row.progress = one.GetFloat("progress", 0);
					row.readX = one.GetDouble("read", 0);
					row.encodeX = one.GetDouble("encode", 0);
					row.encoders = one.GetInt32("encoders", 0);
					row.elapsed = one.GetInt64("elapsed", 0);
					row.finished = one.GetInt32("finished", 0);
					row.total = one.GetInt32("total", 0);
					fRows.push_back(row);
				}
				SetRows(fRows);
				break;
			}
			case kMsgMonitorWidgetAction:
			{
				const BString action = message->GetString("action", "");
				if (action.StartsWith("style")) {
					fStyle = atoi(action.String() + 5);
					Invalidate();
				} else if (action == "handle") {
					fHandles = !fHandles;
					if (fHandles)
						BDragger::ShowAllDraggers();
					else
						BDragger::HideAllDraggers();
				} else if (action == "remove") {
					BMessage remove(B_DELETE_PROPERTY);
					remove.AddSpecifier("Replicant", Name());
					remove.AddSpecifier("Shelf");
					remove.AddSpecifier("View", "PoseView");
					remove.AddSpecifier("Window", "Desktop");
					BMessenger("application/x-vnd.Be-TRAK").SendMessage(&remove,
						(BHandler*)NULL, 1000000);
				} else
					_Action(action.String());
				break;
			}
			default:
				BView::MessageReceived(message);
		}
	}

private:
	void _Register()
	{
		BMessenger app(kSignature);
		if (!app.IsValid())
			return;
		BMessage message(kMsgMonitorWidgetRegister);
		app.SendMessage(&message, BMessenger(this), 200000);
		fHeard = system_time();
	}

	void _Action(const char* action)
	{
		BMessenger app(kSignature);
		if (!app.IsValid()) {
			if (strcmp(action, "show") == 0)
				be_roster->Launch(kSignature);
			return;
		}
		if (strcmp(action, "show") == 0)
			be_roster->ActivateApp(app.Team());
	}

	bool					fHandles = false;
	bool					fWindowed = false;
	BMessenger				fTarget;
	int32					fStyle = WIDGET_LIGHT;
	bigtime_t				fHeard = 0;
	std::vector<MonitorRow>	fRows;
};


// not inline: Tracker looks this symbol up in the app's image
BArchivable*
MonitorWidget::Instantiate(BMessage* archive)
{
	if (!validate_instantiation(archive, "MonitorWidget"))
		return NULL;
	return new MonitorWidget(archive);
}


RipMonitor::RipMonitor(const BMessenger& target)
	:
	BWindow(BRect(80, 80, 200, 200), B_TRANSLATE("Rip monitor"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS),
	fWidget(NULL)
{
	BSize size = MonitorSize(1, be_plain_font->Size() * 38);
	BView* back = new BView(Bounds(), "back", B_FOLLOW_ALL, B_WILL_DRAW);
	back->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	AddChild(back);
	fWidget = new MonitorWidget(BRect(0, 0, size.width - 1, size.height - 1), &target);
	back->AddChild(fWidget);
	ResizeTo(size.width - 1, size.height - 1);
	CenterOnScreen();
	// its thread runs from the start, so rows can be set at any time
	Hide();
	Show();
}


void
RipMonitor::SetRows(const std::vector<MonitorRow>& rows)
{
	if (Lock()) {
		fWidget->SetRows(rows);
		Unlock();
	}
}


bool
RipMonitor::QuitRequested()
{
	if (fDismissed)
		return true;
	Hide();
	return false;
}


void
RipMonitor::Dismiss()
{
	fDismissed = true;
	if (Lock())
		Quit();
}
