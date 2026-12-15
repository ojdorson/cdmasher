#ifndef COVER_WINDOW_H
#define COVER_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include <vector>


class BButton;
class BStringView;
class ZoomView;


// Sent to the owner with "release" when the viewer is closed on another cover.
const uint32 kMsgCoverChosen = 'cChs';
// brings an open viewer to the front
const uint32 kMsgActivateViewer = 'cvAc';
// sent to the owner: open Preferences on the Artwork tab, where cover sizes are set
const uint32 kMsgCoverSizes = 'cvSz';


// Shows covers at full resolution, with zooming and panning, and steps through
// the covers of all matching releases.
class CoverWindow : public BWindow {
public:
	// An empty releaseID stands for an image the user supplied.
								CoverWindow(const BMessenger& owner,
									const std::vector<BString>& releases,
									const std::vector<BString>& labels,
									const BString& releaseID, const BString& path);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			void				_ShowCover();
			void				_Step(int32 step);
			void				_ShowZoom();

			ZoomView*			fView;
			BStringView*		fZoomLabel;
			BButton*			fSizes;
			BString				fDetails;
			BButton*			fPrevious;
			BButton*			fNext;
			BStringView*		fPosition;
			BMessenger			fOwner;
			std::vector<BString> fReleases;
			std::vector<BString> fLabels;			// where each came from
			BStringView*		fSourceLabel;
			void				_ShowSource();
			BString				fSuppliedPath;
			BString				fPath;
			int32				fIndex;
			int32				fFirstIndex;
};


#endif
