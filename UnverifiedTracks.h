#ifndef UNVERIFIED_TRACKS_H
#define UNVERIFIED_TRACKS_H


#include <Messenger.h>
#include <Window.h>

#include "Record.h"

class BColumnListView;
class BFilePanel;
class BListView;


// Sent to the main window for each record a re-check looked at and that now verifies:
// "disc", "track" (number), "album", "title", "by", "confidence".
const uint32 kMsgRecheckVerified = 'rkVr';
// Sent when a re-check ends: "looked" (records asked about), "verified".
const uint32 kMsgRecheckEnded = 'rkEn';
// Ask the main window to re-check every record now.
const uint32 kMsgRecheckNow = 'rkNw';

// Looks again, on a thread of its own, at the records that are due (all of them if force).
// Each is asked about at most every 7 days, a couple of seconds apart.
void StartRecheck(const BMessenger& target, bool force, bool useAccurateRip, bool useCTDB);

// Records that haven't been touched for a year, or that, oldest first, go over the size the
// kept records are meant to stay under.
std::vector<TrackRecord> RecordsToConsiderRemoving();


// The tracks that didn't verify, with what is known of each, and the means to forget them.
class UnverifiedWindow : public BWindow {
public:
								UnverifiedWindow(const BMessenger& owner);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();
	virtual						~UnverifiedWindow();
			void				Refresh();

private:
			void				_FillAlbums();
			void				_FillTracks();
			void				_SaveList(BMessage* message);

			BListView*			fArtists;
			BListView*			fAlbums;
			BColumnListView*	fList;
			BFilePanel*			fSavePanel = NULL;
			BMessenger			fOwner;
			std::vector<TrackRecord>	fRecords;	// all of them
			std::vector<TrackRecord>	fShown;		// the rows of the track list
			BString				fArtistChoice;		// "" for all
			BString				fAlbumChoice;
			bool				fFilling = false;
};


#endif
