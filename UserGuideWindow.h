#ifndef USER_GUIDE_WINDOW_H
#define USER_GUIDE_WINDOW_H


#include <Message.h>
#include <Window.h>

#include "WrappedText.h"


class BListView;
class GuideView;


const uint32 kMsgGuideShow = 'ugSh';
// sent to the main window by a page that links to the guide: "section" names a heading of
// the guide, where it opens
const uint32 kMsgGuideSection = 'ugSc';


// The user guide installed with the package, with its sections listed beside it.
class UserGuideWindow : public BWindow {
public:
								UserGuideWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			BListView*			fSections;
			GuideView*			fGuide;
};


// makes the words in a note open the user guide at a heading, through the handler that
// forwards kMsgGuideSection to the main window
inline void
GuideLink(WrappedText* note, const char* words, const char* section, BHandler* target)
{
	BMessage* open = new BMessage(kMsgGuideSection);
	open->AddString("section", section);
	note->SetLink(words, open, target);
}


#endif
