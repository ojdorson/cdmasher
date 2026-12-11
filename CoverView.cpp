#include "CoverView.h"

#include <Bitmap.h>
#include <Cursor.h>
#include <ControlLook.h>
#include <Messenger.h>
#include <Window.h>
#include <math.h>

#include <algorithm>


CoverView::CoverView()
	:
	BView("cover", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE | B_FRAME_EVENTS),
	fBitmap(NULL),
	fPlaceholder("")
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	float size = be_plain_font->Size() * 8;
	SetExplicitMinSize(BSize(size, size));
	SetExplicitPreferredSize(BSize(size * 1.4, size * 1.4));
	// as tall as the room allows, and exactly as wide as it is tall
	SetExplicitMaxSize(BSize(size * 1.4, B_SIZE_UNLIMITED));
}


CoverView::~CoverView()
{
	delete fBitmap;
}


void
CoverView::SetBitmap(BBitmap* bitmap, const char* placeholder)
{
	delete fBitmap;
	fBitmap = bitmap;
	fPlaceholder = placeholder;
	Invalidate();
}


void
CoverView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	// the layout is busy now; fit the width to the height right after
	if (fabsf(width - height) > 1.5f)
		BMessenger(this).SendMessage('sqre');
}


void
CoverView::Draw(BRect updateRect)
{
	BRect bounds(Bounds());
	// outlined like a button, since a click on it opens the cover options
	rgb_color base = ui_color(B_CONTROL_BACKGROUND_COLOR);
	BRect frame(bounds);
	be_control_look->DrawButtonFrame(this, frame, updateRect, base, ViewColor(),
		BControlLook::B_DEFAULT_BUTTON);
	bounds = frame.InsetByCopy(2, 2);
	if (fBitmap != NULL) {
		BRect source(fBitmap->Bounds());
		float scale = std::min(bounds.Width() / source.Width(),
			bounds.Height() / source.Height());
		BRect target(0, 0, source.Width() * scale, source.Height() * scale);
		target.OffsetBy(bounds.left + (bounds.Width() - target.Width()) / 2,
			bounds.top + (bounds.Height() - target.Height()) / 2);
		DrawBitmap(fBitmap, source, target, B_FILTER_BITMAP_BILINEAR);
		return;
	}
	SetHighUIColor(B_PANEL_TEXT_COLOR);
	DrawString(fPlaceholder, BPoint(bounds.left + (bounds.Width() - StringWidth(fPlaceholder)) / 2,
		bounds.top + bounds.Height() / 2));
}


void
CoverView::MessageReceived(BMessage* message)
{
	if (message->what == 'sqre') {
		float side = Bounds().Height() + 1;
		if (fabsf(ExplicitMinSize().width - side) > 0.5f) {
			SetExplicitMinSize(BSize(side, B_SIZE_UNSET));
			SetExplicitMaxSize(BSize(side, B_SIZE_UNLIMITED));
			SetExplicitPreferredSize(BSize(side, side));
			InvalidateLayout();
		}
		return;
	}
	entry_ref ref;
	if (message->WasDropped() && message->FindRef("refs", &ref) == B_OK) {
		// a copy would still count as dropped, and the window would take it
		// for a folder dropped on a format
		BMessage dropped(kMsgCoverDropped);
		dropped.AddRef("refs", &ref);
		Window()->PostMessage(&dropped);
		return;
	}
	BView::MessageReceived(message);
}


void
CoverView::MouseDown(BPoint where)
{
	if (fBitmap != NULL)
		Window()->PostMessage(kMsgCoverClicked);
}
