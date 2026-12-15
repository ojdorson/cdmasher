#include "CoverWindow.h"

#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <Cursor.h>
#include <LayoutBuilder.h>
#include <Screen.h>
#include <ScrollBar.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TranslationUtils.h>

#include <algorithm>

#include "Lookup.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CoverWindow"


enum {
	kMsgZoomIn = 'zmIn',
	kMsgZoomOut = 'zmOt',
	kMsgZoomFit = 'zmFt',
	kMsgZoomActual = 'zm11',
	kMsgZoomChanged = 'zmCh',
	kMsgPrevious = 'cvPv',
	kMsgNext = 'cvNx',
	kMsgFetched = 'cvFt'
};

static const float kZoomStep = 1.25f;
static const float kMaxZoom = 8.0f;


struct ViewerFetch {
	BMessenger	target;
	BString		releaseID;
};


static int32
ViewerFetchThread(void* data)
{
	ViewerFetch* request = static_cast<ViewerFetch*>(data);
	BString path;
	status_t status = FetchCover(request->releaseID, path);
	BMessage message(kMsgFetched);
	message.AddString("release", request->releaseID);
	message.AddString("path", status == B_OK ? path.String() : "");
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


class ZoomView : public BView {
public:
	ZoomView()
		:
		BView("zoom", B_WILL_DRAW | B_FRAME_EVENTS | B_FULL_UPDATE_ON_RESIZE),
		fBitmap(NULL),
		fZoom(1),
		fFit(true),
		fDragging(false)
	{
		SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
	}

	virtual ~ZoomView()
	{
		delete fBitmap;
	}

	// takes ownership
	void SetBitmap(BBitmap* bitmap)
	{
		delete fBitmap;
		fBitmap = bitmap;
		fFit = true;
		_Apply();
		Invalidate();
	}

	float Zoom() const
	{
		return fZoom;
	}

	virtual void AttachedToWindow()
	{
		MakeFocus();
		_Apply();
	}

	virtual void FrameResized(float width, float height)
	{
		_Apply();
	}

	void Fit()
	{
		fFit = true;
		_Apply();
	}

	void SetZoom(float zoom)
	{
		// keep the middle of the view where it is
		BRect bounds(Bounds());
		BPoint offset = _Offset();
		BPoint middle((bounds.left + bounds.Width() / 2 - offset.x) / fZoom,
			(bounds.top + bounds.Height() / 2 - offset.y) / fZoom);
		fFit = false;
		fZoom = std::max(std::min(zoom, kMaxZoom), std::min(_FitZoom(), 1.0f));
		_Apply();
		_ScrollTo(middle.x * fZoom - bounds.Width() / 2,
			middle.y * fZoom - bounds.Height() / 2);
	}

	virtual void Draw(BRect updateRect)
	{
		if (fBitmap == NULL)
			return;
		BRect target(0, 0, _ImageWidth() - 1, _ImageHeight() - 1);
		target.OffsetBy(_Offset());
		DrawBitmap(fBitmap, fBitmap->Bounds(), target, B_FILTER_BITMAP_BILINEAR);
	}

	virtual void MouseDown(BPoint where)
	{
		MakeFocus();
		fDragging = true;
		fLast = ConvertToScreen(where);
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
	}

	virtual void MouseUp(BPoint where)
	{
		fDragging = false;
	}

	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
	{
		if (!fDragging)
			return;
		BPoint now = ConvertToScreen(where);
		_ScrollTo(Bounds().left + fLast.x - now.x, Bounds().top + fLast.y - now.y);
		fLast = now;
	}

	virtual void MessageReceived(BMessage* message)
	{
		float delta = 0;
		if (message->what == B_MOUSE_WHEEL_CHANGED
			&& message->FindFloat("be:wheel_delta_y", &delta) == B_OK && delta != 0) {
			SetZoom(delta < 0 ? fZoom * kZoomStep : fZoom / kZoomStep);
			return;
		}
		BView::MessageReceived(message);
	}

	virtual void KeyDown(const char* bytes, int32 count)
	{
		switch (bytes[0]) {
			case '+':
			case '=':
				SetZoom(fZoom * kZoomStep);
				break;
			case '-':
				SetZoom(fZoom / kZoomStep);
				break;
			case '0':
				Fit();
				break;
			case '1':
				SetZoom(1);
				break;
			case B_LEFT_ARROW:
				Window()->PostMessage(kMsgPrevious);
				break;
			case B_RIGHT_ARROW:
				Window()->PostMessage(kMsgNext);
				break;
			case B_ESCAPE:
				Window()->PostMessage(B_QUIT_REQUESTED);
				break;
			default:
				BView::KeyDown(bytes, count);
		}
	}

private:
	float _ImageWidth() const
	{
		return (fBitmap->Bounds().Width() + 1) * fZoom;
	}

	float _ImageHeight() const
	{
		return (fBitmap->Bounds().Height() + 1) * fZoom;
	}

	float _FitZoom() const
	{
		if (fBitmap == NULL)
			return 1;
		return std::min((Bounds().Width() + 1) / (fBitmap->Bounds().Width() + 1),
			(Bounds().Height() + 1) / (fBitmap->Bounds().Height() + 1));
	}

	// centres an image smaller than the view
	BPoint _Offset() const
	{
		return BPoint(std::max(0.0f, floorf((Bounds().Width() - _ImageWidth()) / 2)),
			std::max(0.0f, floorf((Bounds().Height() - _ImageHeight()) / 2)));
	}

	void _ScrollTo(float x, float y)
	{
		x = std::max(0.0f, std::min(x, _ImageWidth() - Bounds().Width() - 1));
		y = std::max(0.0f, std::min(y, _ImageHeight() - Bounds().Height() - 1));
		ScrollTo(floorf(x), floorf(y));
	}

	void _Apply()
	{
		if (fBitmap == NULL || Window() == NULL)
			return;
		if (fFit)
			fZoom = std::min(_FitZoom(), 1.0f);

		float sizes[2] = { Bounds().Width() + 1, Bounds().Height() + 1 };
		float images[2] = { _ImageWidth(), _ImageHeight() };
		orientation directions[2] = { B_HORIZONTAL, B_VERTICAL };
		for (int i = 0; i < 2; i++) {
			BScrollBar* bar = ScrollBar(directions[i]);
			if (bar == NULL)
				continue;
			float range = std::max(0.0f, images[i] - sizes[i]);
			bar->SetRange(0, range);
			bar->SetProportion(range > 0 ? sizes[i] / images[i] : 1);
			bar->SetSteps(20, sizes[i] * 0.9f);
		}
		_ScrollTo(Bounds().left, Bounds().top);
		Invalidate();
		Window()->PostMessage(kMsgZoomChanged);
	}

	BBitmap*	fBitmap;
	float		fZoom;
	bool		fFit;
	bool		fDragging;
	BPoint		fLast;
};


CoverWindow::CoverWindow(const BMessenger& owner, const std::vector<BString>& releases,
	const std::vector<BString>& labels, const BString& releaseID, const BString& path)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Cover"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fOwner(owner),
	fReleases(releases),
	fLabels(labels),
	fPath(path),
	fIndex(0)
{
	if (releaseID.IsEmpty()) {
		fSuppliedPath = path;
		fReleases.insert(fReleases.begin(), "");
		fLabels.insert(fLabels.begin(), B_TRANSLATE("Your own image"));
	}
	for (size_t i = 0; i < fReleases.size(); i++) {
		if (fReleases[i] == releaseID)
			fIndex = i;
	}
	fFirstIndex = fIndex;

	fView = new ZoomView();
	fZoomLabel = new BStringView("zoom level", "");
	fSizes = new BButton("sizes", B_TRANSLATE("Cover sizes" B_UTF8_ELLIPSIS),
		new BMessage(kMsgCoverSizes));
	fSizes->SetToolTip(B_TRANSLATE("How big the cover is saved and embedded: Preferences, "
		"Artwork tab."));
	fSourceLabel = new BStringView("source label", "");
	fSourceLabel->SetFont(be_bold_font);
	fPosition = new BStringView("position", "");
	fPrevious = new BButton("previous cover", "◀", new BMessage(kMsgPrevious));
	fNext = new BButton("next cover", "▶", new BMessage(kMsgNext));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(new BScrollView("scroll", fView, 0, true, true, B_NO_BORDER))
		.AddGroup(B_HORIZONTAL)
			.SetInsets(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING, B_USE_SMALL_SPACING, 0)
			.Add(fSourceLabel)
			.AddGlue()
		.End()
		.AddGroup(B_HORIZONTAL)
			.SetInsets(B_USE_SMALL_SPACING)
			.Add(fPrevious)
			.Add(fPosition)
			.Add(fNext)
			.AddStrut(B_USE_BIG_SPACING)
			.Add(new BButton("zoom out", "−", new BMessage(kMsgZoomOut)))
			.Add(new BButton("zoom in", "+", new BMessage(kMsgZoomIn)))
			.Add(new BButton("fit", B_TRANSLATE("Fit"), new BMessage(kMsgZoomFit)))
			.Add(new BButton("actual size", "100%", new BMessage(kMsgZoomActual)))
			.AddGlue()
			.Add(fZoomLabel)
			.AddStrut(B_USE_BIG_SPACING)
			.Add(fSizes)
		.End();

	BRect screen = BScreen().Frame();
	float side = std::min(screen.Height() * 0.8f, screen.Width() * 0.8f);
	ResizeTo(side, side);
	CenterOnScreen();
	AddShortcut('W', B_COMMAND_KEY, new BMessage(B_QUIT_REQUESTED));
	fPrevious->SetEnabled(fReleases.size() > 1);
	fNext->SetEnabled(fReleases.size() > 1);
	BString position;
	position.SetToFormat(B_TRANSLATE("%d of %d"), (int)fIndex + 1, (int)fReleases.size());
	fPosition->SetText(position);
	_ShowSource();
	_ShowCover();
}


// says where the cover on show came from
void
CoverWindow::_ShowSource()
{
	fSourceLabel->SetText(fIndex < (int32)fLabels.size() ? fLabels[fIndex].String() : "");
}


bool
CoverWindow::QuitRequested()
{
	// leaving the viewer on another cover chooses it
	if (fIndex != fFirstIndex && !fPath.IsEmpty()) {
		BMessage chosen(kMsgCoverChosen);
		chosen.AddString("release", fReleases[fIndex]);
		fOwner.SendMessage(&chosen);
	}
	return true;
}


void
CoverWindow::_ShowCover()
{
	BBitmap* bitmap = fPath.IsEmpty() ? NULL : BTranslationUtils::GetBitmap(fPath.String());
	fDetails = "";
	if (bitmap != NULL) {
		fDetails.SetToFormat("%d × %d", (int)bitmap->Bounds().IntegerWidth() + 1,
			(int)bitmap->Bounds().IntegerHeight() + 1);
	}
	fView->SetBitmap(bitmap);
	_ShowZoom();
}


void
CoverWindow::_Step(int32 step)
{
	int32 count = fReleases.size();
	if (count < 2)
		return;
	fIndex = (fIndex + step + count) % count;

	BString position;
	position.SetToFormat(B_TRANSLATE("%d of %d"), (int)fIndex + 1, (int)count);
	fPosition->SetText(position);
	_ShowSource();

	const BString& release = fReleases[fIndex];
	fPath = release.IsEmpty() ? fSuppliedPath : BString();
	_ShowCover();
	if (!release.IsEmpty()) {
		fZoomLabel->SetText(B_TRANSLATE("Loading" B_UTF8_ELLIPSIS));
		ViewerFetch* request = new ViewerFetch{ BMessenger(this), release };
		resume_thread(spawn_thread(ViewerFetchThread, "viewer cover", B_NORMAL_PRIORITY,
			request));
	}
}


void
CoverWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgActivateViewer:
			Activate();
			break;
		case kMsgPrevious:
			_Step(-1);
			break;
		case kMsgNext:
			_Step(1);
			break;
		case kMsgFetched:
			// the user may have moved on while this one was loading
			if (fReleases[fIndex] == message->GetString("release", "")) {
				fPath = message->GetString("path", "");
				_ShowCover();
				if (fPath.IsEmpty())
					fZoomLabel->SetText(B_TRANSLATE("Couldn't load this cover"));
			}
			break;
		case kMsgZoomIn:
			fView->SetZoom(fView->Zoom() * kZoomStep);
			break;
		case kMsgZoomOut:
			fView->SetZoom(fView->Zoom() / kZoomStep);
			break;
		case kMsgZoomFit:
			fView->Fit();
			break;
		case kMsgCoverSizes:
			fOwner.SendMessage(kMsgCoverSizes);
			break;

		case kMsgZoomActual:
			fView->SetZoom(1);
			break;
		case kMsgZoomChanged:
			_ShowZoom();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}


void
CoverWindow::_ShowZoom()
{
	BString text;
	if (fDetails.IsEmpty())
		return;
	text.SetToFormat("%s · %d%%", fDetails.String(), (int)roundf(fView->Zoom() * 100));
	fZoomLabel->SetText(text);
}
