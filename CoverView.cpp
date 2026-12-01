#include "CoverView.h"

#include <Bitmap.h>
#include <Cursor.h>
#include <ControlLook.h>
#include <Window.h>

#include <algorithm>


CoverView::CoverView()
	:
	BView("cover", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
	fBitmap(NULL),
	fPlaceholder("")
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	float size = be_plain_font->Size() * 10;
	SetExplicitSize(BSize(size, size));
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
CoverView::Draw(BRect updateRect)
{
	BRect bounds(Bounds());
	if (fBitmap != NULL) {
		BRect source(fBitmap->Bounds());
		float scale = std::min(bounds.Width() / source.Width(),
			bounds.Height() / source.Height());
		BRect target(0, 0, source.Width() * scale, source.Height() * scale);
		target.OffsetBy((bounds.Width() - target.Width()) / 2,
			(bounds.Height() - target.Height()) / 2);
		DrawBitmap(fBitmap, source, target, B_FILTER_BITMAP_BILINEAR);
		return;
	}
	SetHighColor(tint_color(ViewColor(), B_DARKEN_2_TINT));
	StrokeRect(bounds);
	SetHighUIColor(B_PANEL_TEXT_COLOR);
	DrawString(fPlaceholder, BPoint((bounds.Width() - StringWidth(fPlaceholder)) / 2,
		bounds.Height() / 2));
}


void
CoverView::MessageReceived(BMessage* message)
{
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
