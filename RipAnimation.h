#ifndef RIP_ANIMATION_H
#define RIP_ANIMATION_H


#include <Entry.h>
#include <String.h>
#include <View.h>

#include <vector>


class BBitmap;
class BMessageRunner;


// What a rip is doing, drawn: a disc that fills as it's read, bits that turn into
// notes, and at the end the saved files in a small Tracker window that opens the
// real folder.
class RipAnimation : public BView {
public:
								RipAnimation();
	virtual						~RipAnimation();

			// the disc this belongs to, as the tray tells them apart
			void				SetTrayOwner(const void* owner) { fTrayOwner = owner; }
			void				Reset();
			void				Start();
			// shares of the chosen audio, 0 to 1; "checked" is careful reading's
			// second pass. mayStall is false while no progress is expected; moving says the drive
			// is still delivering even when a track read again adds nothing to the shares.
			void				SetReading(float read, float checked, bool checking,
									bool mayStall, bool moving = false);
			// the reader has no track in hand: only encoding is left, or it's waiting
			void				SetEncoding(float read, float checked);
			void				Finish(const entry_ref& folder,
									const std::vector<BString>& files);
			// where each troubled track is, as a share of the chosen audio
			void				Fail(const std::vector<float>& places,
									const entry_ref& folder = entry_ref(),
									const std::vector<BString>& files = std::vector<BString>());
			// before Finish: the rip is saved, but AccurateRip disagreed with some of it
			void				SetMismatch(bool mismatch) { fMismatch = mismatch; }

	virtual	void				AttachedToWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				FrameResized(float width, float height);
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragged);

private:
			const void*			fTrayOwner = this;
			enum State {
				IDLE,
				READING,
				ENCODING,
				CHECKING,
				DONE,
				PROBLEM
			};

			void				_SetState(State state);
			void				_Tray();
			void				_Animate(bool animate);
			void				_Paint(BView* view, BRect bounds);
			void				_PaintDisc(BView* view, BPoint center, float rx, float ry,
									float unit, bool stalled, float phase);
			void				_PaintStream(BView* view, float from, float to,
									float middle, float spread, float unit, float phase);
			void				_PaintFiles(BView* view, BRect frame, float unit,
									int32 shown);
			float				_Unit() const;
			bool				_Stalled() const;

			State				fState;
			float				fRead;
			float				fChecked;
			bool				fMismatch = false;
			bool				fMayStall;
			bigtime_t			fAdvanced;		// when reading last moved on
			bigtime_t			fSince;			// when this state began
			bigtime_t			fStarted;		// when this rip began
			std::vector<float>	fPlaces;
			std::vector<BString> fFiles;
			entry_ref			fFolder;
			BRect				fFilesFrame;	// clickable, empty unless shown
			BBitmap*			fBuffer;
			BView*				fCanvas;
			BBitmap*			fIcon;
			BMessageRunner*		fRunner;
};


#endif
