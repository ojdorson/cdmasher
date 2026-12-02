#ifndef TAG_SYNC_WINDOW_H
#define TAG_SYNC_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include <atomic>
#include <vector>


class BButton;
class BFilePanel;
class BStringView;


const uint32 kMsgTagSyncShow = 'tsSh';


// Library > Update tags from attributes: copies changes made to the attributes, in
// Tracker for example, into the tags inside the files of the music folders, or of one
// folder picked instead.
class TagSyncWindow : public BWindow {
public:
								TagSyncWindow(const std::vector<BString>& folders);
	virtual						~TagSyncWindow();

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			void				_SetFolders(const std::vector<BString>& folders);
			void				_Start(bool apply);
			void				_Finished(BMessage* message);
			void				_UpdateControls();

			std::vector<BString>	fFolders;
			BFilePanel*			fPanel;
			thread_id			fThread;
			std::atomic<bool>	fCancel;
			bool				fApplying;

			std::vector<BStringView*>	fFolderNames;
			BStringView*		fStatus;
			BButton*			fCheck;
			BButton*			fUpdate;
			BButton*			fStop;
};


#endif
