#ifndef COVER_VIEW_H
#define COVER_VIEW_H


#include <View.h>


class BBitmap;


// Sent to the window with "refs" when an image file is dropped on the cover.
const uint32 kMsgCoverDropped = 'cDrp';
const uint32 kMsgCoverClicked = 'cClk';


class CoverView : public BView {
public:
								CoverView();
	virtual						~CoverView();

			// takes ownership
			void				SetBitmap(BBitmap* bitmap, const char* placeholder);

	virtual	void				FrameResized(float width, float height);
	virtual	void				Draw(BRect updateRect);
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				MouseDown(BPoint where);

private:
			BBitmap*			fBitmap;
			const char*			fPlaceholder;
};


#endif
