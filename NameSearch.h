#ifndef NAME_SEARCH_H
#define NAME_SEARCH_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include "Lookup.h"

class BButton;
class BCheckBox;
class BColumnListView;
class BTextControl;
class BStringView;


// Sent to the owner when a release is chosen: "release", a MusicBrainz ID, or "discogs:" and
// a Discogs release number.
const uint32 kMsgNameChosen = 'nmCh';


// For a disc nothing matched well, or matched only on its length: search MusicBrainz (and Discogs, when
// it can be asked) by the artist and the album or track name, or give a release ID or web
// address, and choose the release the disc belongs to.
class NameSearchWindow : public BWindow {
public:
								NameSearchWindow(const BMessenger& owner, const BString& artist,
									const BString& title, int32 trackCount,
									const std::vector<bigtime_t>& trackLengths, bool useDiscogs);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			void				_Search();
			void				_Show(const std::vector<NameHit>& hits);
			void				_UpdateButtons();

			BMessenger			fOwner;
			BTextControl*		fArtist;
			BTextControl*		fTitle;
			BTextControl*		fID;
			bool				fUseDiscogs;
			BButton*			fSearch;
			BButton*			fUse;
			BStringView*		fStatus;
			BColumnListView*	fList;
			std::vector<NameHit>	fHits;
			int32				fTrackCount;
			std::vector<bigtime_t>	fTrackLengths;
			BCheckBox*			fShowOthers;
			int32				fGeneration = 0;
};


#endif
