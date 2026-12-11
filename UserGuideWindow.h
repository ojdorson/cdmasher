#ifndef USER_GUIDE_WINDOW_H
#define USER_GUIDE_WINDOW_H


#include <Window.h>


class BListView;
class GuideView;


const uint32 kMsgGuideShow = 'ugSh';


// The user guide installed with the package, with its sections listed beside it.
class UserGuideWindow : public BWindow {
public:
								UserGuideWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			BListView*			fSections;
			GuideView*			fGuide;
};


#endif
