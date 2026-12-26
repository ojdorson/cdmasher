#ifndef GUIDE_LINK_H
#define GUIDE_LINK_H


#include <Message.h>

#include "WrappedText.h"


// sent to the main window by a page that links to the guide: "section" names a heading of
// the guide, where it opens
const uint32 kMsgGuideSection = 'ugSc';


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
