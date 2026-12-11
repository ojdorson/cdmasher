#ifndef LIBRARY_WINDOW_H
#define LIBRARY_WINDOW_H


#include <Window.h>

#include <Messenger.h>
#include <StringList.h>

#include <atomic>
#include <vector>

#include "Indexes.h"


class BButton;
class BCheckBox;
class BGroupView;
class BStringView;


const uint32 kMsgLibraryShow = 'lbSh';
// sent to the owner with "skip" strings: drives the user unchecked
const uint32 kMsgLibrarySkipped = 'lbSk';


class LibraryWindow : public BWindow {
public:
								LibraryWindow(const BMessenger& owner,
									const BStringList& skipped);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			void				_FillDrives();
			void				_ShowStatus();
			void				_ShowOptional();
			std::vector<dev_t>	_CheckedDrives() const;
			void				_RememberChoices();
			void				_UpdateControls();
			void				_UpdateAttributes();
			void				_AddIndexes();
			bool				_Wanted(int32 i) const;
			void				_ReindexChecked();
			void				_Reindex(const std::vector<dev_t>& devices);
			void				_Finished(BMessage* message);

			struct Drive {
				dev_t			device;
				BString			name;
				BCheckBox*		box;
				BStringView*	state;
			};

			BMessenger			fOwner;
			BStringList			fSkipped;
			std::vector<Drive>	fDrives;
			thread_id			fThread;
			std::atomic<bool>	fCancel;

			BGroupView*			fDriveList;
			BCheckBox*			fOptional[kMaxMusicIndexes];
			bool				fPresent[kMaxMusicIndexes];	// checked only because it exists
			BStringView*		fAttributeState;
			BButton*			fAttributeButton;
			BButton*			fReindex;
			BStringView*		fStatus;
			BButton*			fAdd;
			BButton*			fStop;
};


#endif
