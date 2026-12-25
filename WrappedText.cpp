#include "WrappedText.h"

#include <Cursor.h>
#include <Font.h>
#include <Layout.h>
#include <LayoutUtils.h>
#include <Looper.h>
#include <Window.h>

#include <math.h>

#include <algorithm>


WrappedText::WrappedText(const char* text)
	:
	BView("paragraph", B_WILL_DRAW | B_FRAME_EVENTS),
	fText(text),
	fLinkMessage(NULL),
	fLinkTarget(NULL)
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	SetHighUIColor(B_PANEL_TEXT_COLOR);
}


WrappedText::~WrappedText()
{
	delete fLinkMessage;
}


void
WrappedText::SetText(const char* text)
{
	fText = text;
	fMeasured = false;
	InvalidateLayout();
	Invalidate();
}


void
WrappedText::SetLink(const char* linkText, BMessage* message, BHandler* target)
{
	fLinkText = linkText;
	fMeasured = false;
	delete fLinkMessage;
	fLinkMessage = message;
	fLinkTarget = target;
	Invalidate();
}


void
WrappedText::SetItalic(const char* italicText)
{
	fItalicText = italicText;
	fMeasured = false;
	InvalidateLayout();
	Invalidate();
}


BFont
WrappedText::_Font(bool italic) const
{
	BFont font;
	GetFont(&font);
	if (italic)
		font.SetFace(B_ITALIC_FACE);
	return font;
}


// Splits the text into words and measures them, again only if the font has changed.
void
WrappedText::_Measure() const
{
	BFont font;
	GetFont(&font);
	if (fMeasured && font == fMeasuredWith)
		return;
	fMeasured = true;
	fMeasuredWith = font;
	fPieces.clear();
	fSpace = font.StringWidth(" ");
	font_height height;
	font.GetHeight(&height);
	fLine = ceilf(height.ascent + height.descent + height.leading);
	int32 linkStart = fLinkText.IsEmpty() ? -1 : fText.FindFirst(fLinkText);
	int32 linkEnd = linkStart + fLinkText.Length();
	int32 italicStart = fItalicText.IsEmpty() ? -1 : fText.FindFirst(fItalicText);
	int32 italicEnd = italicStart + fItalicText.Length();
	const BFont italic = _Font(true);
	int32 start = 0;
	while (start <= fText.Length()) {
		int32 end = fText.FindFirst(' ', start);
		if (end < 0)
			end = fText.Length();
		Piece piece;
		fText.CopyInto(piece.text, start, end - start);
		piece.link = linkStart >= 0 && start >= linkStart && start < linkEnd;
		piece.italic = italicStart >= 0 && start >= italicStart && start < italicEnd;
		piece.width = font.StringWidth(piece.text.String());
		piece.italicWidth = piece.italic ? italic.StringWidth(piece.text.String())
			: piece.width;
		fPieces.push_back(piece);
		start = end + 1;
	}
}


float
WrappedText::_LineHeight() const
{
	_Measure();
	return fLine;
}


int32
WrappedText::_Lines(float width) const
{
	_Measure();
	int32 lines = 1;
	float x = 0;
	for (const Piece& piece : fPieces) {
		const float size = piece.italic ? piece.italicWidth : piece.width;
		if (x > 0 && x + fSpace + size > width) {
			lines++;
			x = 0;
		}
		x += (x > 0 ? fSpace : 0) + size;
	}
	return lines;
}


void
WrappedText::_Place(float width, std::vector<Word>& words, int32& lines) const
{
	_Measure();
	lines = 1;
	float x = 0;
	words.reserve(fPieces.size());
	for (const Piece& piece : fPieces) {
		const float size = piece.italic ? piece.italicWidth : piece.width;
		if (x > 0 && x + fSpace + size > width) {
			lines++;
			x = 0;
		}
		if (x > 0)
			x += fSpace;
		Word word;
		word.text = piece.text;
		word.link = piece.link;
		word.italic = piece.italic;
		word.x = x;
		word.line = lines - 1;
		x += size;
		words.push_back(word);
	}
}


float
WrappedText::_Height(float width) const
{
	return _Lines(width) * _LineHeight();
}


void
WrappedText::Draw(BRect)
{
	std::vector<Word> words;
	int32 lines;
	_Place(Bounds().Width() + 1, words, lines);
	BFont font;
	GetFont(&font);
	font_height height;
	font.GetHeight(&height);
	const float step = _LineHeight();
	const float space = font.StringWidth(" ");
	const Word* before = NULL;
	for (const Word& word : words) {
		float y = ceilf(height.ascent) + word.line * step;
		if (word.link) {
			SetHighUIColor(B_LINK_TEXT_COLOR);
			DrawString(word.text.String(), BPoint(word.x, y));
			float right = word.x + font.StringWidth(word.text.String());
			// the underline runs across the space between two words of the link
			bool joined = before != NULL && before->link && before->line == word.line;
			StrokeLine(BPoint(joined ? word.x - space : word.x, y + 2), BPoint(right, y + 2));
			SetHighUIColor(B_PANEL_TEXT_COLOR);
		} else if (word.italic) {
			BFont italic = _Font(true);
			SetFont(&italic, B_FONT_FACE | B_FONT_FAMILY_AND_STYLE);
			DrawString(word.text.String(), BPoint(word.x, y));
			SetFont(&font, B_FONT_FACE | B_FONT_FAMILY_AND_STYLE);
		} else
			DrawString(word.text.String(), BPoint(word.x, y));
		before = &word;
	}
}


bool
WrappedText::_OverLink(BPoint where) const
{
	if (fLinkMessage == NULL || fLinkText.IsEmpty())
		return false;
	std::vector<Word> words;
	int32 lines;
	_Place(Bounds().Width() + 1, words, lines);
	BFont font;
	GetFont(&font);
	const float step = _LineHeight();
	for (const Word& word : words) {
		if (!word.link)
			continue;
		BRect box(word.x, word.line * step, word.x + font.StringWidth(word.text.String()),
			(word.line + 1) * step);
		if (box.Contains(where))
			return true;
	}
	return false;
}


void
WrappedText::MouseDown(BPoint where)
{
	if (_OverLink(where) && Looper() != NULL)
		Looper()->PostMessage(new BMessage(*fLinkMessage), fLinkTarget);
}


void
WrappedText::MouseMoved(BPoint where, uint32 transit, const BMessage*)
{
	BCursor cursor(transit != B_EXITED_VIEW && _OverLink(where) ? B_CURSOR_ID_FOLLOW_LINK
		: B_CURSOR_ID_SYSTEM_DEFAULT);
	SetViewCursor(&cursor);
}


BSize
WrappedText::MinSize()
{
	// the width it can still be read at; the height follows from the width, so the
	// least it can ask for is one line
	return BLayoutUtils::ComposeSize(ExplicitMinSize(),
		BSize(be_plain_font->Size() * 20, _Height(1e6)));
}


BSize
WrappedText::MaxSize()
{
	return BLayoutUtils::ComposeSize(ExplicitMaxSize(),
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
}


BSize
WrappedText::PreferredSize()
{
	float width = be_plain_font->Size() * 50;
	return BLayoutUtils::ComposeSize(ExplicitPreferredSize(), BSize(width, _Height(width)));
}


bool
WrappedText::HasHeightForWidth()
{
	return true;
}


void
WrappedText::GetHeightForWidth(float width, float* min, float* max, float* preferred)
{
	float height = _Height(width);
	if (min != NULL)
		*min = height;
	if (max != NULL)
		*max = height;
	if (preferred != NULL)
		*preferred = height;
}


void
WrappedText::FrameResized(float, float)
{
	Invalidate();
}


void
FitWindowToText(BWindow* window, bool keepWidth)
{
	BLayout* layout = window->GetLayout();
	if (layout == NULL)
		return;
	float width = keepWidth ? window->Bounds().Width() + 1
		: ceilf(layout->PreferredSize().width);
	float height;
	layout->GetHeightForWidth(width, NULL, NULL, &height);
	height = ceilf(height);
	if (height > window->Bounds().Height() + 1 || width > window->Bounds().Width() + 1)
		window->ResizeTo(std::max(width, window->Bounds().Width() + 1) - 1,
			std::max(height, window->Bounds().Height() + 1) - 1);
}
