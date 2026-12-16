#include "Tray.h"

#include <math.h>

#include <algorithm>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Autolock.h>
#include <Application.h>
#include <Bitmap.h>
#include <Deskbar.h>
#include <Dragger.h>
#include <StringView.h>
#include <Font.h>
#include <Locker.h>
#include <Message.h>
#include <MessageRunner.h>
#include <PopUpMenu.h>
#include <MenuItem.h>
#include <Roster.h>
#include <View.h>
#include <Window.h>

#include <map>
#include <vector>


static const char* const kSignature = "application/x-vnd.OJDorson-CDMasher";
static const char* const kDeskbarName = "CDMasherTray";


// ---- app side: who to tell, and what they were last told

static BLocker sLock("tray");
static std::vector<BMessenger> sViews;
static bool sPresent = false;
static BString sArtist, sTitle;
static TrayState sState = TRAY_NO_DISC;
static float sFraction = 0;
static float sSent = -1;
static bool sClosed = false;

// every disc in the window reports on its own; the tray shows them together
struct DiscReport {
	bool		present = false;
	BString		artist, title;
	TrayState	state = TRAY_NO_DISC;
	float		fraction = 0;
};
static std::map<const void*, DiscReport> sReports;


static void
Combine()
{
	if (sClosed) {
		sState = TRAY_CLOSED;
		return;
	}
	sPresent = false;
	sState = TRAY_NO_DISC;
	sFraction = 0;
	int ripping = 0;
	float total = 0;
	const DiscReport* shown = NULL;
	for (const auto& entry : sReports) {
		const DiscReport& report = entry.second;
		sPresent = sPresent || report.present;
		if (report.state == TRAY_RIPPING) {
			ripping++;
			total += report.fraction;
			if (ripping == 1)
				shown = &report;
		} else if (ripping == 0 && report.state > sState) {
			sState = report.state;
			sFraction = report.fraction;
			shown = &report;
		} else if (shown == NULL && report.present)
			shown = &report;
	}
	if (ripping > 0) {
		sState = TRAY_RIPPING;
		sFraction = total / ripping;
	}
	sArtist = shown != NULL ? shown->artist : BString();
	sTitle = shown != NULL ? shown->title : BString();
	if (ripping > 1) {
		sArtist = "";
		sTitle.SetToFormat("%d discs", ripping);
	}
}


static void
Push(BMessage* extra = NULL)
{
	BMessage status(kMsgTrayStatus);
	const TrayState shown = (sState == TRAY_NO_DISC && sPresent) ? TRAY_DISC : sState;
	status.AddInt32("state", shown);
	status.AddFloat("progress", sFraction);
	status.AddString("artist", sArtist);
	status.AddString("title", sTitle);
	for (size_t i = 0; i < sViews.size();) {
		if (sViews[i].SendMessage(&status, (BHandler*)NULL, 200000) != B_OK)
			sViews.erase(sViews.begin() + i);
		else
			i++;
	}
	sSent = sFraction;
}


void
TrayRegister(const BMessenger& view)
{
	BAutolock lock(sLock);
	for (const BMessenger& known : sViews) {
		if (known == view)
			return;
	}
	sViews.push_back(view);
	Push();
}


void
TraySetDisc(const void* owner, bool present, const BString& artist, const BString& title)
{
	BAutolock lock(sLock);
	DiscReport& report = sReports[owner];
	report.present = present;
	report.artist = artist;
	report.title = title;
	if (!present && report.state != TRAY_RIPPING)
		report.state = TRAY_NO_DISC;
	Combine();
	Push();
}


void
TraySetProgress(const void* owner, TrayState state, float fraction)
{
	BAutolock lock(sLock);
	DiscReport& report = sReports[owner];
	if (state == report.state && fabsf(fraction - report.fraction) < 0.005f)
		return;
	report.state = state;
	report.fraction = fraction;
	TrayState before = sState;
	float shownBefore = sFraction;
	Combine();
	if (sState == before && fabsf(sFraction - shownBefore) < 0.005f && sState == TRAY_RIPPING)
		return;
	Push();
}


void
TrayForget(const void* owner)
{
	BAutolock lock(sLock);
	sReports.erase(owner);
	Combine();
	Push();
}


void
TrayAppQuit()
{
	BAutolock lock(sLock);
	sClosed = true;
	Combine();
	Push();
}


// ---- the replicant

enum { STYLE_LIGHT = 0, STYLE_DARK, STYLE_PANEL };


class _EXPORT TrayView : public BView {
public:
	TrayView(BRect frame, bool widget)
		:
		BView(frame, widget ? "CDMasherWidget" : kDeskbarName, B_FOLLOW_NONE,
			B_WILL_DRAW | B_PULSE_NEEDED | B_FRAME_EVENTS),
		fWidget(widget)
	{
		_SetBackground();
		if (widget) {
			// the handle lives inside the widget, bottom right, so a copy placed on the
			// desktop keeps it
			BRect handle(0, 0, 6, 6);
			handle.OffsetTo(frame.Width() - 7, frame.Height() - 7);
			AddChild(new BDragger(handle, this, B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM));
		}
	}

	TrayView(BMessage* archive)
		:
		BView(archive),
		fWidget(archive->GetBool("widget", false)),
		fStyle(archive->GetInt32("style", STYLE_LIGHT))
	{
		_SetBackground();
	}

	static BArchivable* Instantiate(BMessage* archive);

	virtual status_t Archive(BMessage* archive, bool deep = true) const
	{
		status_t status = BView::Archive(archive, deep);
		if (status == B_OK)
			status = archive->AddString("add_on", kSignature);
		if (status == B_OK)
			status = archive->AddBool("widget", fWidget);
		if (status == B_OK)
			status = archive->AddInt32("style", fStyle);
		return status;
	}

	virtual void AttachedToWindow()
	{
		fState = TRAY_CLOSED;
		_Register();
	}

	virtual void DetachedFromWindow()
	{
		delete fRunner;
		fRunner = NULL;
	}

	virtual void Pulse()
	{
		if (system_time() - fHeard <= 4000000)
			return;
		if (!BMessenger(kSignature).IsValid()) {
			// the app has quit
			if (fState != TRAY_NO_DISC || !fTitle.IsEmpty()) {
				fState = TRAY_NO_DISC;
				fProgress = 0;
				fArtist = "";
				fTitle = "";
				delete fRunner;
				fRunner = NULL;
				Invalidate();
			}
		} else {
			// the app may have been started (or restarted) since
			_Register();
		}
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kMsgTrayStatus:
			{
				fHeard = system_time();
				fState = (TrayState)message->GetInt32("state", TRAY_NO_DISC);
				fProgress = message->GetFloat("progress", 0);
				fArtist = message->GetString("artist", "");
				fTitle = message->GetString("title", "");
				const bool spin = fState == TRAY_RIPPING;
				if (spin && fRunner == NULL)
					fRunner = new BMessageRunner(this, new BMessage('cdAn'), 80000);
				else if (!spin) {
					delete fRunner;
					fRunner = NULL;
				}
				Invalidate();
				break;
			}
			case kMsgTrayAction:
			{
				const BString action = message->GetString("action", "");
				if (action == "remove")
					BDeskbar().RemoveItem(kDeskbarName);
				else if (action.StartsWith("style")) {
					fStyle = atoi(action.String() + 5);
					Invalidate();
				} else if (action == "handle") {
					fHandles = !fHandles;
					if (fHandles) BDragger::ShowAllDraggers(); else BDragger::HideAllDraggers();
				} else if (action == "removewidget") {
					BMessage remove(B_DELETE_PROPERTY);
					remove.AddSpecifier("Replicant", Name());
					remove.AddSpecifier("Shelf");
					remove.AddSpecifier("View", "PoseView");
					remove.AddSpecifier("Window", "Desktop");
					BMessenger("application/x-vnd.Be-TRAK").SendMessage(&remove,
						(BHandler*)NULL, 1000000);
				}
				else
					_Action(action.String());
				break;
			}
			case 'cdAn':
				fPhase = fmodf(fPhase + 14, 360);
				Invalidate();
				break;
			default:
				BView::MessageReceived(message);
		}
	}

	virtual void MouseDown(BPoint where)
	{
		uint32 buttons = 0;
		Window()->CurrentMessage()->FindInt32("buttons", (int32*)&buttons);
		if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
			_Action("show");
			return;
		}
		BPopUpMenu* menu = new BPopUpMenu("tray", false, false);
		menu->SetAsyncAutoDestruct(true);
		auto add = [&](const char* label, const char* action, bool enabled) {
			BMessage* message = new BMessage(kMsgTrayAction);
			message->AddString("action", action);
			BMenuItem* item = new BMenuItem(label, message);
			item->SetTarget(this);
			item->SetEnabled(enabled);
			menu->AddItem(item);
		};
		add("Show CD Masher", "show", true);
		menu->AddSeparatorItem();
		add("Show Rip monitor", "monitor", fState != TRAY_CLOSED);
		menu->AddSeparatorItem();
		add("Rip all discs", "rip", fState == TRAY_DISC || fState == TRAY_DONE
			|| fState == TRAY_PROBLEM);
		add("Eject all discs", "eject", fState != TRAY_NO_DISC && fState != TRAY_RIPPING
			&& fState != TRAY_CLOSED);
		menu->AddSeparatorItem();
		if (fWidget) {
			add("Light text", "style0", true);
			add("Dark text", "style1", true);
			add("Panel background", "style2", true);
			menu->AddSeparatorItem();
			add("Show or hide drag handle", "handle", true);
			add("Remove from desktop", "removewidget", true);
		} else {
			add("Remove from Deskbar", "remove", true);
		}
		menu->Go(ConvertToScreen(where), true, true, true);
	}

	virtual void Draw(BRect)
	{
		const BRect bounds = Bounds();
		const rgb_color panel = ui_color(B_PANEL_BACKGROUND_COLOR);
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		// On the desktop the replicant has no panel of its own unless asked: light or
		// dark text with a contrasting shadow, chosen from its menu for the wallpaper.
		// In the setup window it's always on the window's grey.
		const bool onDesktop = fWidget && Window() != NULL
			&& Window()->Look() != B_TITLED_WINDOW_LOOK;
		const int32 style = onDesktop ? fStyle : STYLE_PANEL;
		const bool shadow = fWidget && style != STYLE_PANEL;
		const rgb_color text = style == STYLE_LIGHT ? make_color(255, 255, 255)
			: style == STYLE_DARK ? make_color(0, 0, 0) : ui_color(B_PANEL_TEXT_COLOR);
		if (fWidget && style == STYLE_PANEL) {
			SetDrawingMode(B_OP_COPY);
			SetHighColor(panel);
			FillRect(bounds);
			if (onDesktop) {
				SetHighColor(tint_color(panel, B_DARKEN_2_TINT));
				StrokeRect(bounds);
			}
		}
		fShadowLight = style == STYLE_DARK;

		const float side = fWidget ? 64 : bounds.Height() - 1;
		BRect disc(0, 0, side - 1, side - 1);
		disc.OffsetTo(fWidget ? 10 : (bounds.Width() - side) / 2, fWidget ? 10 : (bounds.Height() - side) / 2);
		_PaintDisc(disc);
		if (!fWidget)
			return;

		SetDrawingMode(B_OP_OVER);
		SetHighColor(text);
		BFont bold(be_bold_font), plain(be_plain_font);
		float x = disc.right + 12;
		const float width = bounds.right - x - 8;
		font_height fh;
		plain.GetHeight(&fh);
		const float line = ceilf(fh.ascent + fh.descent + fh.leading);
		float y = bounds.top + 10 + fh.ascent;

		BString title = fTitle, artist = fArtist, status;
		switch (fState) {
			case TRAY_CLOSED: status = "CD Masher isn't running"; break;
			case TRAY_NO_DISC: status = "No disc"; break;
			case TRAY_DISC: status = "Disc ready to rip"; break;
			case TRAY_RIPPING:
				status.SetToFormat("Ripping %d%%", (int)(fProgress * 100 + 0.5f));
				break;
			case TRAY_DONE: status = "Done"; break;
			case TRAY_PROBLEM: status = "Needs a look"; break;
		}
		if (fState == TRAY_CLOSED || fState == TRAY_NO_DISC) {
			title = "CD Masher";
			artist = "";
		}
		SetFont(&bold);
		BString line1(title);
		bold.TruncateString(&line1, B_TRUNCATE_END, width);
		_Text(line1.String(), BPoint(x, y), shadow);
		SetFont(&plain);
		y += line;
		if (artist.Length() > 0) {
			plain.TruncateString(&artist, B_TRUNCATE_END, width);
			_Text(artist.String(), BPoint(x, y), shadow);
			y += line;
		}
		SetHighColor(style == STYLE_LIGHT ? make_color(225, 225, 225)
			: style == STYLE_DARK ? make_color(45, 45, 45) : tint_color(text, B_LIGHTEN_1_TINT));
		_Text(status.String(), BPoint(x, y), shadow);

		if (fState == TRAY_RIPPING) {
			BRect bar(10, bounds.bottom - 14, bounds.right - 10, bounds.bottom - 9);
			SetDrawingMode(B_OP_ALPHA);
			SetHighColor(0, 0, 0, 110);
			FillRoundRect(bar, 3, 3);
			SetDrawingMode(B_OP_COPY);
			BRect done = bar;
			done.right = bar.left + bar.Width() * fProgress;
			SetHighColor(0, 120, 215);
			FillRoundRect(done, 3, 3);
		}
	}

private:
	void _Text(const char* string, BPoint at, bool shadow)
	{
		if (shadow) {
			const rgb_color keep = HighColor();
			if (fShadowLight)
				SetHighColor(255, 255, 255, 170);
			else
				SetHighColor(0, 0, 0, 160);
			SetDrawingMode(B_OP_ALPHA);
			DrawString(string, at + BPoint(1, 1));
			SetDrawingMode(B_OP_OVER);
			SetHighColor(keep);
		}
		DrawString(string, at);
	}

	void _SetBackground()
	{
		// the Deskbar item shows what's behind it; the widget is a solid panel
		SetViewColor(B_TRANSPARENT_COLOR);
	}

	// The disc is drawn pixel by pixel so the hole is truly clear: silver with a
	// colour sheen that turns while ripping, a hub ring, and a rim that fills as
	// the rip goes on.
	void _PaintDisc(BRect r)
	{
		const int size = (int)(r.Width() + 1);
		if (size < 8)
			return;
		rgb_color accent = { 120, 120, 120, 255 };
		switch (fState) {
			case TRAY_RIPPING: accent = (rgb_color){ 0, 120, 215, 255 }; break;
			case TRAY_DONE: accent = (rgb_color){ 40, 160, 60, 255 }; break;
			case TRAY_PROBLEM: accent = (rgb_color){ 215, 120, 0, 255 }; break;
			default: break;
		}
		const bool live = fState != TRAY_NO_DISC && fState != TRAY_CLOSED;
		// progress is a wedge over the disc's face; done and problems are a badge
		const float shown = fState == TRAY_RIPPING ? fProgress : 0;
		BBitmap bitmap(BRect(0, 0, size - 1, size - 1), B_RGBA32);
		uint8* bits = (uint8*)bitmap.Bits();
		const float radius = size / 2.0f;
		const float phase = fPhase * M_PI / 180;
		for (int y = 0; y < size; y++) {
			uint32* row = (uint32*)(bits + y * bitmap.BytesPerRow());
			for (int x = 0; x < size; x++) {
				const float dx = x + 0.5f - radius, dy = y + 0.5f - radius;
				const float distance = sqrtf(dx * dx + dy * dy);
				const float edge = std::max(0.0f, std::min(1.0f, radius - distance));
				const float hole = std::max(0.0f, std::min(1.0f,
					(distance - radius * 0.17f) * 2));
				float alpha = edge * hole;
				if (alpha <= 0) {
					row[x] = 0;
					continue;
				}
				const float unit = distance / radius;
				const float angle = atan2f(dx, -dy);	// 0 at the top, clockwise
				const float turn = (angle < 0 ? angle + 2 * M_PI : angle) / (2 * M_PI);
				float red, green, blue;
				if (unit < 0.34f) {
					// the clear hub ring
					red = green = blue = 225;
					alpha *= 0.55f;
				} else {
					// silver, brightened in two sectors that sweep round
					const float sheen = 0.5f + 0.5f * cosf(2 * (angle - phase));
					const float base = live ? 178 : 168;
					const float light = base + 60 * sheen;
					// a faint rainbow, as on a real disc
					red = light + 14 * cosf(angle * 3 - phase);
					green = light + 14 * cosf(angle * 3 - phase + 2.1f);
					blue = light + 14 * cosf(angle * 3 - phase + 4.2f);
					if (turn <= shown) {
						red = red * 0.4f + accent.red * 0.6f;
						green = green * 0.4f + accent.green * 0.6f;
						blue = blue * 0.4f + accent.blue * 0.6f;
					}
					if (shown > 0 && shown < 1 && fabsf(turn - shown) * M_PI * 2 * unit * radius
							< 0.7f) {
						// the wedge's leading edge
						red = accent.red * 0.6f; green = accent.green * 0.6f;
						blue = accent.blue * 0.6f;
					}
				}
				if (unit > 0.94f) {
					// a darker rim keeps the shape on any background
					red *= 0.55f; green *= 0.55f; blue *= 0.55f;
				}
				red = std::min(255.0f, std::max(0.0f, red));
				green = std::min(255.0f, std::max(0.0f, green));
				blue = std::min(255.0f, std::max(0.0f, blue));
				const uint8 a = (uint8)(alpha * (live ? 255 : 200));
				// premultiplied, BGRA in memory
				row[x] = ((uint32)a << 24) | ((uint32)(red * a / 255) << 16)
					| ((uint32)(green * a / 255) << 8) | (uint32)(blue * a / 255);
			}
		}
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
		DrawBitmap(&bitmap, r.LeftTop());

		if (fState == TRAY_DONE || fState == TRAY_PROBLEM) {
			// a badge in the corner: a check when done, an exclamation mark for problems
			const float d = std::max(8.0f, size * 0.5f);
			BRect badge(r.right - d + 1, r.bottom - d + 1, r.right, r.bottom);
			SetDrawingMode(B_OP_ALPHA);
			SetHighColor(accent);
			FillEllipse(badge);
			SetHighColor(tint_color(accent, B_DARKEN_2_TINT));
			SetPenSize(1);
			StrokeEllipse(badge);
			SetHighColor(255, 255, 255);
			SetPenSize(std::max(1.0f, d / 6));
			const BPoint c((badge.left + badge.right) / 2, (badge.top + badge.bottom) / 2);
			if (fState == TRAY_DONE) {
				StrokeLine(BPoint(c.x - d * 0.24f, c.y), BPoint(c.x - d * 0.06f, c.y + d * 0.2f));
				StrokeLine(BPoint(c.x - d * 0.06f, c.y + d * 0.2f),
					BPoint(c.x + d * 0.26f, c.y - d * 0.22f));
			} else {
				StrokeLine(BPoint(c.x, c.y - d * 0.26f), BPoint(c.x, c.y + d * 0.06f));
				StrokeLine(BPoint(c.x, c.y + d * 0.24f), BPoint(c.x, c.y + d * 0.24f));
			}
			SetPenSize(1);
		}
	}

	void _Register()
	{
		BMessenger app(kSignature);
		if (!app.IsValid()) {
			if (fState != TRAY_CLOSED) {
				fState = TRAY_CLOSED;
				Invalidate();
			}
			return;
		}
		BMessage message(kMsgTrayRegister);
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
		BMessage message(kMsgTrayAction);
		message.AddString("action", action);
		app.SendMessage(&message);
	}

public:
private:
	bool		fWidget;
	bool		fHandles = false;
	int32		fStyle = STYLE_LIGHT;
	bool		fShadowLight = false;
	TrayState	fState = TRAY_CLOSED;
	float		fProgress = 0;
	float		fPhase = 0;
	BString		fArtist, fTitle;
	bigtime_t	fHeard = 0;
	BMessageRunner*	fRunner = NULL;
};

// not inline: Tracker and Deskbar look this symbol up in the app's image
BArchivable*
TrayView::Instantiate(BMessage* archive)
{
	if (!validate_instantiation(archive, "TrayView"))
		return NULL;
	return new TrayView(archive);
}


extern "C" _EXPORT BView*
instantiate_deskbar_item(float maxWidth, float maxHeight)
{
	const float side = maxHeight < 16 ? 16 : maxHeight;
	return new TrayView(BRect(0, 0, side - 1, side - 1), false);
}


// ---- the app's menu items

class TrayWindow : public BWindow {
public:
	TrayWindow()
		:
		BWindow(BRect(200, 200, 559, 369), "Desktop replicant",
			B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS)
	{
		BView* back = new BView(Bounds(), "back", B_FOLLOW_ALL, B_WILL_DRAW);
		back->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
		AddChild(back);
		TrayView* widget = new TrayView(BRect(20, 14, 279, 109), true);
		back->AddChild(widget);
		BStringView* hint = new BStringView(BRect(20, 124, 340, 144),
			"hint", "Drag the lower-right handle to the desktop.");
		back->AddChild(hint);
	}

	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == 'cdWf')
			Activate();
		else
			BWindow::MessageReceived(message);
	}
};



bool
TrayDeskbarHas()
{
	return BDeskbar().HasItem(kDeskbarName);
}


void
TrayDeskbarToggle()
{
	BDeskbar deskbar;
	if (deskbar.HasItem(kDeskbarName)) {
		deskbar.RemoveItem(kDeskbarName);
		return;
	}
	app_info info;
	if (be_app->GetAppInfo(&info) == B_OK) {
		int32 id;
		deskbar.AddItem(&info.ref, &id);
	}
}


void
TrayPutOnDesktop()
{
	// the replicant way: a window holds a live copy with its drag handle, and dropping
	// the handle on the desktop leaves a copy there
	static BMessenger sOpen;
	if (sOpen.IsValid()) {
		sOpen.SendMessage('cdWf');
		return;
	}
	BWindow* window = new TrayWindow();
	sOpen = BMessenger(window);
	window->Show();
}
