#include "RipAnimation.h"
#include "Tray.h"

#include <Bitmap.h>
#include <Catalog.h>
#include <Cursor.h>
#include <IconUtils.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <Mime.h>
#include <Path.h>
#include <Window.h>

#include <math.h>

#include <algorithm>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "RipAnimation"


static const uint32 kMsgFrame = 'aFrm';
static const bigtime_t kFrameTime = 50000;
static const bigtime_t kLoop = 2880000;			// once through the moving parts
static const bigtime_t kStallTime = 1500000;
static const bigtime_t kSlideTime = 700000;		// the disc moving over as a rip starts
static const bigtime_t kFileTime = 220000;		// between files appearing
static const size_t kShownFiles = 4;
static const float kHub = 0.34f;				// of the disc's radius

static const rgb_color kOrange = { 255, 138, 31, 255 };
static const rgb_color kTeal = { 0, 142, 151, 255 };
static const rgb_color kRed = { 205, 45, 35, 255 };
static const rgb_color kWhite = { 255, 255, 255, 255 };


static void
SetColor(BView* view, rgb_color color, float alpha)
{
	view->SetHighColor(color.red, color.green, color.blue, (uint8)(255 * alpha));
}


static void
DrawNote(BView* view, BPoint at, float s, bool pair)
{
	for (int n = 0; n < (pair ? 2 : 1); n++) {
		BPoint head(at.x + n * 10 * s, at.y + 4 * s - n * 2 * s);
		view->FillEllipse(head, 4.2f * s, 3.2f * s);
		view->FillRect(BRect(head.x + 2.4f * s, head.y - 14 * s, head.x + 4.2f * s, head.y));
	}
	BPoint top(at.x + 2.4f * s, at.y - 10 * s);
	if (pair) {
		view->FillTriangle(top, top + BPoint(11.8f * s, -2 * s),
			top + BPoint(11.8f * s, 1.6f * s));
		view->FillTriangle(top, top + BPoint(11.8f * s, 1.6f * s), top + BPoint(0, 3.6f * s));
	} else
		view->FillTriangle(top, top + BPoint(8 * s, 6 * s), top + BPoint(1.8f * s, 4 * s));
}


// one line through three points, so the corner is joined
static void
DrawCheck(BView* view, BPoint at, float s, float width)
{
	BPoint points[3] = { at + BPoint(-4.6f * s, 0.2f * s), at + BPoint(-1.4f * s, 3.4f * s),
		at + BPoint(4.8f * s, -3.4f * s) };
	view->SetPenSize(width);
	view->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);
	view->StrokePolygon(points, 3, false);
	view->SetPenSize(1);
}


static void
DrawCross(BView* view, BPoint at, float s, float unit)
{
	view->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);
	for (int pass = 0; pass < 2; pass++) {
		SetColor(view, pass == 0 ? kWhite : kRed, 1);
		view->SetPenSize((pass == 0 ? 4.4f : 2.2f) * unit);
		view->StrokeLine(at + BPoint(-s, -s), at + BPoint(s, s));
		view->StrokeLine(at + BPoint(-s, s), at + BPoint(s, -s));
	}
	view->SetPenSize(1);
}


// the radius that holds this share of the disc's data area, since a CD fills it
// evenly from the inside out
static float
Radius(float share)
{
	const float outer = 0.97f;
	return sqrtf(kHub * kHub + share * (outer * outer - kHub * kHub));
}


static BBitmap*
FileIcon(const char* path, int32 size)
{
	BBitmap* bitmap = new BBitmap(BRect(0, 0, size - 1, size - 1), B_RGBA32);
	BMimeType guess;
	if (BMimeType::GuessMimeType(path, &guess) != B_OK)
		guess.SetTo("audio");
	for (const char* name : { guess.Type(), "audio" }) {
		BMimeType type(name);
		uint8* data = NULL;
		size_t length = 0;
		if (type.GetIcon(&data, &length) == B_OK) {
			status_t status = BIconUtils::GetVectorIcon(data, length, bitmap);
			delete[] data;
			if (status == B_OK)
				return bitmap;
		}
	}
	delete bitmap;
	return NULL;
}


RipAnimation::RipAnimation()
	:
	BView("animation", B_WILL_DRAW | B_FRAME_EVENTS),
	fState(IDLE),
	fRead(0),
	fChecked(0),
	fMayStall(true),
	fAdvanced(0),
	fSince(0),
	fStarted(0),
	fBuffer(NULL),
	fCanvas(NULL),
	fIcon(NULL),
	fRunner(NULL)
{
	// each frame is drawn whole, off screen, so nothing needs clearing first
	SetViewColor(B_TRANSPARENT_COLOR);
	float em = be_plain_font->Size();
	SetExplicitMinSize(BSize(em * 8, em * 7));
	SetExplicitPreferredSize(BSize(em * 38, em * 7));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
}


RipAnimation::~RipAnimation()
{
	delete fRunner;
	delete fBuffer;
	delete fIcon;
}


void
RipAnimation::Reset()
{
	fRead = fChecked = 0;
	fMismatch = false;
	fPlaces.clear();
	fFiles.clear();
	_SetState(IDLE);
}


void
RipAnimation::Start()
{
	Reset();
	fMayStall = true;
	fStarted = system_time();
	// nothing can look stalled while the disc is still moving over
	fAdvanced = fStarted + kSlideTime;
	_SetState(READING);
}


void
RipAnimation::SetReading(float read, float checked, bool checking, bool mayStall, bool moving)
{
	// a track read again by another method must not run the rings backwards
	if (moving || read > fRead || checked > fChecked)
		fAdvanced = system_time();
	fRead = std::max(fRead, read);
	fChecked = std::max(fChecked, checked);
	fMayStall = mayStall;
	State state = checking ? CHECKING : READING;
	if (fState != state) {
		fAdvanced = std::max(fAdvanced, system_time());
		_SetState(state);
	}
	_Tray();
}


void
RipAnimation::SetEncoding(float read, float checked)
{
	fRead = std::max(fRead, read);
	fChecked = std::max(fChecked, checked);
	if (fState != ENCODING)
		_SetState(ENCODING);
	_Tray();
}


void
RipAnimation::Finish(const entry_ref& folder, const std::vector<BString>& files)
{
	fFolder = folder;
	fFiles = files;
	delete fIcon;
	fIcon = NULL;
	if (!files.empty()) {
		BPath path(&folder);
		path.Append(files[0].String());
		fIcon = FileIcon(path.Path(), (int32)(14 * _Unit()));
	}
	fRead = 1;
	_SetState(DONE);
}


void
RipAnimation::Fail(const std::vector<float>& places, const entry_ref& folder,
	const std::vector<BString>& files)
{
	fPlaces = places;
	fFolder = folder;
	fFiles = files;
	delete fIcon;
	fIcon = NULL;
	if (!files.empty()) {
		BPath path(&folder);
		path.Append(files[0].String());
		fIcon = FileIcon(path.Path(), (int32)(14 * _Unit()));
	}
	fRead = 1;
	_SetState(PROBLEM);
}


void
RipAnimation::AttachedToWindow()
{
	BView::AttachedToWindow();
	_Animate(fState == READING || fState == CHECKING || fState == ENCODING);
}


void
RipAnimation::Draw(BRect updateRect)
{
	BRect bounds(Bounds().OffsetToCopy(B_ORIGIN));
	if (fBuffer == NULL || fBuffer->Bounds() != bounds) {
		delete fBuffer;
		fBuffer = new BBitmap(bounds, B_BITMAP_ACCEPTS_VIEWS, B_RGBA32);
		fCanvas = new BView(bounds, "canvas", B_FOLLOW_NONE, B_WILL_DRAW);
		fBuffer->AddChild(fCanvas);
	}
	if (!fBuffer->Lock())
		return;
	_Paint(fCanvas, bounds);
	fCanvas->Sync();
	fBuffer->Unlock();
	DrawBitmap(fBuffer, B_ORIGIN);
}


void
RipAnimation::FrameResized(float width, float height)
{
	Invalidate();
}


void
RipAnimation::MessageReceived(BMessage* message)
{
	if (message->what != kMsgFrame) {
		BView::MessageReceived(message);
		return;
	}
	// once the files have all arrived there's nothing left to move
	if (fState == DONE && system_time() - fSince > kFileTime * (bigtime_t)(kShownFiles + 1))
		_Animate(false);
	if (!Window()->IsMinimized() && !IsHidden())
		Invalidate();
}


void
RipAnimation::MouseDown(BPoint where)
{
	if (!fFilesFrame.Contains(where))
		return;
	BMessage open(B_REFS_RECEIVED);
	open.AddRef("refs", &fFolder);
	BMessenger("application/x-vnd.Be-TRAK").SendMessage(&open);
}


void
RipAnimation::MouseMoved(BPoint where, uint32 transit, const BMessage* dragged)
{
	bool over = transit != B_EXITED_VIEW && fFilesFrame.Contains(where);
	BCursor cursor(over ? B_CURSOR_ID_FOLLOW_LINK : B_CURSOR_ID_SYSTEM_DEFAULT);
	SetViewCursor(&cursor);
	SetToolTip(over ? B_TRANSLATE("Open this folder in Tracker") : (const char*)NULL);
}


void
RipAnimation::_SetState(State state)
{
	fState = state;
	fSince = system_time();
	fFilesFrame = BRect();
	if (state != DONE)
		SetToolTip((const char*)NULL);
	_Animate(state != IDLE && state != PROBLEM);
	_Tray();
	Invalidate();
}


// the Deskbar item and desktop widget follow along
void
RipAnimation::_Tray()
{
	switch (fState) {
		case IDLE:
			TraySetProgress(fTrayOwner, TRAY_NO_DISC, 0);
			break;
		case DONE:
			TraySetProgress(fTrayOwner, TRAY_DONE, 1);
			break;
		case PROBLEM:
			TraySetProgress(fTrayOwner, TRAY_PROBLEM, 1);
			break;
		default:
			TraySetProgress(fTrayOwner, TRAY_RIPPING,
				fChecked > 0 ? (fRead + fChecked) / 2 : fRead);
	}
}


void
RipAnimation::_Animate(bool animate)
{
	delete fRunner;
	fRunner = NULL;
	if (animate && Window() != NULL) {
		BMessage frame(kMsgFrame);
		fRunner = new BMessageRunner(BMessenger(this), &frame, kFrameTime);
	}
}


// the drawing is designed 100 units tall, and keeps that size in a taller view
float
RipAnimation::_Unit() const
{
	return std::min((Bounds().Height() + 1) / 100, be_plain_font->Size() * 8.75f / 100);
}


bool
RipAnimation::_Stalled() const
{
	return (fState == READING || fState == CHECKING) && fMayStall
		&& system_time() - fAdvanced > kStallTime;
}


void
RipAnimation::_Paint(BView* view, BRect bounds)
{
	view->SetDrawingMode(B_OP_COPY);
	view->SetHighColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	view->SetLowColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	view->FillRect(bounds);
	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->SetFlags(view->Flags() | B_SUBPIXEL_PRECISE);

	const float unit = _Unit();
	// centred in whatever height there is
	bounds.InsetBy(0, floorf(std::max(0.0f, bounds.Height() + 1 - 100 * unit) / 2));
	const float ry = floorf(42 * unit);
	const float rx = ry * 1.4f;
	// at rest the disc waits at the right; a rip begins by moving it to the left,
	// out of the way of what comes off it
	float moved = 0;
	if (fState != IDLE) {
		moved = std::min(1.0f, (system_time() - fStarted) / (float)kSlideTime);
		moved = moved * moved * (3 - 2 * moved);
	}
	const float left = bounds.left + rx + 6 * unit;
	const float rest = bounds.right - rx - 14 * unit;
	BPoint center(rest + (left - rest) * moved,
		bounds.top + bounds.Height() / 2 - 2 * unit);
	if ((fState == DONE || fState == PROBLEM) && !fFiles.empty() && moved >= 1) {
		// the disc waits close to the list of files
		const float room = std::min(208 * unit, bounds.right - (center.x + rx - 8 * unit)
			- 70 * unit);
		center.x = std::max(center.x, bounds.right - room - 8 * unit - 16 * unit - rx);
	}
	const float phase = (system_time() % kLoop) / (float)kLoop;
	const bool stalled = _Stalled();
	_PaintDisc(view, center, rx, ry, unit, stalled, phase);

	const float from = center.x + rx - 8 * unit;
	const float to = bounds.right - 14 * unit;
	fFilesFrame = BRect();
	if (stalled) {
		BFont font(be_bold_font);
		font.SetSize(15 * unit);
		view->SetFont(&font);
		for (int k = 0; k < 3; k++) {
			SetColor(view, kTeal, 0.35f);
			view->DrawString(k % 2 ? "1" : "0",
				BPoint(from + (20 + k * 17) * unit, center.y + (k % 2 ? 14 : -6) * unit));
			float glow = 0.3f + 0.7f * std::max(0.0f,
				sinf((phase * 2 - k * 0.15f) * 2 * M_PI));
			view->SetHighColor(110, 114, 120, (uint8)(255 * glow));
			view->FillEllipse(BPoint(from + (to - from) * 0.45f + k * 18 * unit,
				center.y + 3 * unit), 4 * unit, 4 * unit);
		}
	} else if ((fState == READING || fState == CHECKING || fState == ENCODING)
		&& moved >= 1) {
		_PaintStream(view, from, to, center.y, ry, unit, phase);
	} else if (fState == DONE || fState == PROBLEM) {
		const float width = std::min(208 * unit, bounds.right - from - 70 * unit);
		BRect files(bounds.right - width - 8 * unit, bounds.top + 1 * unit,
			bounds.right - 8 * unit, bounds.bottom - 1 * unit);
		const bool list = !fFiles.empty();
		BPoint mark((center.x + rx + (list ? files.left : bounds.right - width)) / 2,
			center.y + 2 * unit);
		if (fState == DONE || list) {
			// the check sits on the disc's upper right corner, half on and half off
			mark = BPoint(center.x + rx - 22 * unit, center.y - ry + 22 * unit);
			SetColor(view, kWhite, 1);
			view->FillEllipse(mark, 24.5f * unit, 24.5f * unit);
		}
		SetColor(view, fState == DONE && !fMismatch ? kTeal : kRed, 1);
		view->FillEllipse(mark, 22 * unit, 22 * unit);
		SetColor(view, kWhite, 1);
		if (fState == DONE) {
			if (fMismatch) {
				view->SetPenSize(6 * unit);
				view->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);
				view->StrokeLine(mark + BPoint(-9 * unit, -9 * unit),
					mark + BPoint(9 * unit, 9 * unit));
				view->StrokeLine(mark + BPoint(-9 * unit, 9 * unit),
					mark + BPoint(9 * unit, -9 * unit));
				view->SetPenSize(1);
			} else
				DrawCheck(view, mark + BPoint(0, 0.5f * unit), unit * 2.5f, 6 * unit);
		} else {
			view->FillRoundRect(BRect(mark.x - 3 * unit, mark.y - 13 * unit,
				mark.x + 3 * unit, mark.y + 4 * unit), 3 * unit, 3 * unit);
			view->FillEllipse(mark + BPoint(0, 11 * unit), 3.4f * unit, 3.4f * unit);
		}
		// the folder of what was ripped, whatever came of it
		if (list) {
			_PaintFiles(view, files, unit,
				1 + (int32)((system_time() - fSince) / kFileTime));
			fFilesFrame = files;
		}
	}
	view->PopState();
}


void
RipAnimation::_PaintDisc(BView* view, BPoint center, float rx, float ry, float unit,
	bool stalled, float phase)
{
	const bool spinning = (fState == READING || fState == CHECKING) && !stalled;
	const float turn = spinning ? phase * 360
		: stalled ? 25 + sinf(phase * 2 * M_PI) * 3 : 25;
	auto disc = [&](BPoint at, float scale) {
		view->FillEllipse(at, rx * scale, ry * scale);
	};

	view->SetHighColor(0, 0, 0, 45);
	disc(center + BPoint(5 * unit, 5 * unit), 1);
	view->SetHighColor(105, 110, 116, 255);
	disc(center + BPoint(0, 3 * unit), 1);
	view->SetHighColor(196, 200, 205, 255);
	disc(center, 1);

	if (fRead > 0) {
		SetColor(view, kOrange, 0.59f);
		disc(center, Radius(fRead));
	}
	if (fChecked > 0) {
		view->SetHighColor(196, 200, 205, 255);
		disc(center, Radius(fChecked));
		SetColor(view, kTeal, 0.67f);
		disc(center, Radius(fChecked));
	}
	// light caught on the surface is what shows the turning
	for (int side = 0; side < 2; side++) {
		float angle = turn + side * 180;
		view->SetHighColor(255, 255, 255, 125);
		view->FillArc(center, rx - 1, ry - 1, angle, 30);
		view->SetHighColor(255, 255, 255, 55);
		view->FillArc(center, rx - 1, ry - 1, angle + 30, 18);
	}
	view->SetHighColor(80, 84, 90, 255);
	view->StrokeEllipse(center, rx, ry);
	view->SetHighColor(226, 228, 231, 255);
	disc(center, kHub);
	view->SetHighColor(110, 114, 120, 255);
	view->StrokeEllipse(center, rx * kHub, ry * kHub);
	view->SetHighColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	disc(center, 0.12f);
	view->SetHighColor(110, 114, 120, 255);
	view->StrokeEllipse(center, rx * 0.12f, ry * 0.12f);

	// a few crosses at each troubled track's distance out; around the disc they
	// stand for nothing
	for (size_t i = 0; fState == PROBLEM && i < fPlaces.size() && i < 6; i++) {
		float at = Radius(fPlaces[i]);
		for (int n = 0; n < 3; n++) {
			float angle = (25 + 133 * i + 23 * n) * M_PI / 180;
			DrawCross(view, center + BPoint(cosf(angle) * rx * at, sinf(angle) * ry * at),
				3.4f * unit, unit);
		}
	}
}


// bits leave the disc and become notes, or checks while careful reading compares;
// with the disc read, only notes still come out
void
RipAnimation::_PaintStream(BView* view, float from, float to, float middle, float spread,
	float unit, float phase)
{
	BFont font(be_bold_font);
	const int count = 16;
	for (int k = 0; k < count; k++) {
		float u = fmodf(phase + (float)k / count, 1.0f);
		// as the rip starts, only what has had time to leave the disc is there
		if (system_time() - fStarted - kSlideTime < (bigtime_t)(u * kLoop))
			continue;
		float lane = ((k * 5) % 7 - 3) / 3.0f;
		float x = from + (to - from) * u;
		float y = middle + lane * spread * 0.78f * std::min(1.0f, u * 2.2f)
			+ sinf(u * 9 + k) * 3 * unit + 2 * unit;
		float fade = std::min(1.0f, std::min(u / 0.08f, (1 - u) / 0.12f));
		float turned = std::max(0.0f, std::min(1.0f, (u - 0.46f) / 0.14f));
		if (turned < 1 && fState != ENCODING) {
			font.SetSize(15 * unit * (1.05f - 0.4f * turned));
			view->SetFont(&font);
			SetColor(view, kTeal, fade * (1 - turned));
			view->DrawString(((k * 11) % 5) % 2 ? "1" : "0", BPoint(x, y + 5 * unit));
		}
		if (turned <= 0)
			continue;
		if (fState == CHECKING) {
			SetColor(view, kTeal, fade * turned);
			DrawCheck(view, BPoint(x, y), unit * (0.9f + 0.4f * turned), 2.8f * unit);
		} else {
			SetColor(view, kOrange, fade * turned);
			DrawNote(view, BPoint(x, y), unit * (0.65f + 0.5f * turned), k % 3 == 0);
		}
	}
}


void
RipAnimation::_PaintFiles(BView* view, BRect frame, float unit, int32 shown)
{
	BFont bold(be_bold_font);
	BFont plain(be_plain_font);
	bold.SetSize(10.5f * unit);
	plain.SetSize(10.5f * unit);
	const float tab = 16 * unit;
	const float caption = 14 * unit;
	BRect body(frame.left, frame.top + tab, frame.right - 3 * unit, frame.bottom - caption);

	view->SetHighColor(0, 0, 0, 40);
	view->FillRect(body.OffsetByCopy(3 * unit, 2 * unit));

	BString title(fFolder.name);
	bold.TruncateString(&title, B_TRUNCATE_END, body.Width() - 30 * unit);
	BRect tabFrame(frame.left, frame.top,
		frame.left + bold.StringWidth(title) + 30 * unit, frame.top + tab);
	view->SetHighColor(ui_color(B_WINDOW_TAB_COLOR));
	view->FillRect(tabFrame);
	view->SetHighColor(tint_color(ui_color(B_WINDOW_TAB_COLOR), B_DARKEN_3_TINT));
	view->StrokeRect(tabFrame);
	view->StrokeRect(BRect(frame.left + 5 * unit, frame.top + 4 * unit,
		frame.left + 13 * unit, frame.top + 12 * unit));
	view->SetFont(&bold);
	view->SetHighColor(ui_color(B_WINDOW_TEXT_COLOR));
	view->DrawString(title, BPoint(frame.left + 21 * unit, frame.top + 11.5f * unit));

	view->SetHighColor(ui_color(B_DOCUMENT_BACKGROUND_COLOR));
	view->FillRect(body);
	view->SetHighColor(130, 130, 130, 255);
	view->StrokeRect(body);
	view->SetFont(&plain);
	const float row = (body.Height() - 4 * unit) / kShownFiles;
	for (int32 i = 0; i < shown && i < (int32)fFiles.size() && i < (int32)kShownFiles; i++) {
		float y = body.top + 2 * unit + i * row;
		if (fIcon != NULL) {
			float size = fIcon->Bounds().Width() + 1;
			view->DrawBitmap(fIcon, BPoint(body.left + 6 * unit, y + (row - size) / 2));
		}
		BString name(fFiles[i]);
		plain.TruncateString(&name, B_TRUNCATE_MIDDLE, body.Width() - 28 * unit);
		view->SetHighColor(ui_color(B_DOCUMENT_TEXT_COLOR));
		view->DrawString(name, BPoint(body.left + 24 * unit, y + row / 2 + 3.8f * unit));
	}

	const char* hint = B_TRANSLATE("Click to open the folder");
	view->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	view->DrawString(hint, BPoint(body.left + (body.Width() - plain.StringWidth(hint)) / 2,
		frame.bottom - 2.5f * unit));
}
