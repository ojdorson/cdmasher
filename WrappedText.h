#ifndef WRAPPED_TEXT_H
#define WRAPPED_TEXT_H


#include <Font.h>
#include <String.h>
#include <View.h>

#include <vector>


class BHandler;
class BWindow;


// A paragraph that wraps to the width it's given and asks for the height that takes,
// so a window opens at the right size and extra room goes elsewhere.
class WrappedText : public BView {
public:
								WrappedText(const char* text);
	virtual						~WrappedText();

			void				SetText(const char* text);
			// the first occurrence of italicText is set in italics
			void				SetItalic(const char* italicText);
			// the first occurrence of linkText is drawn as a link; clicking it sends
			// a copy of message to target
			void				SetLink(const char* linkText, BMessage* message,
									BHandler* target);

	virtual	void				Draw(BRect updateRect);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragMessage);
	virtual	BSize				MinSize();
	virtual	BSize				MaxSize();
	virtual	BSize				PreferredSize();
	virtual	bool				HasHeightForWidth();
	virtual	void				GetHeightForWidth(float width, float* min, float* max,
									float* preferred);
	virtual	void				FrameResized(float width, float height);

private:
			struct Word {
				BString			text;
				float			x;
				int32			line;
				bool			link;
				bool			italic;
			};

			void				_Place(float width, std::vector<Word>& words,
									int32& lines) const;
			float				_LineHeight() const;
			BFont				_Font(bool italic) const;
			float				_Height(float width) const;
			bool				_OverLink(BPoint where) const;

			BString				fText;
			BString				fLinkText;
			BString				fItalicText;
			BMessage*			fLinkMessage;
			BHandler*			fLinkTarget;
};


// Opens a resizable window tall enough for its wrapped paragraphs at its natural width.
void	FitWindowToText(BWindow* window);


#endif
