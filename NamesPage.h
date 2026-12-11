#ifndef NAMES_PAGE_H
#define NAMES_PAGE_H


#include <GroupView.h>
#include <Messenger.h>
#include <String.h>

#include <vector>

#include "Album.h"


class BButton;
class BStringView;
class BTextControl;


// "album pattern" and "compilation pattern" strings, only ever usable ones
const uint32 kMsgPrefsNames = 'prNm';


// The File names tab: the patterns new files are named by, with an example of each
// and the tags that can be clicked into them.
class NamesPage : public BGroupView {
public:
								NamesPage(const BMessenger& owner);

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			// the owner's patterns, and the disc to show them with, if there is one
			void				Update(BMessage* message);

private:
			void				_SetPatterns(const NamePatterns& patterns);
			void				_Insert(const char* tag);
			void				_Changed();
			void				_ShowExamples();

			BMessenger			fOwner;
			NamePatterns		fSent;		// what the owner has
			Track				fTrack;
			Album				fSample;
			BTextControl*		fAlbum;
			BTextControl*		fCompilation;
			BTextControl*		fLast;		// where a clicked tag goes
			BStringView*		fAlbumExample;
			BStringView*		fCompilationExample;
			BButton*			fStandard;
			std::vector<BButton*> fTags;
};


#endif
