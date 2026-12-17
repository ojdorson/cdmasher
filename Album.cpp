#include "Album.h"

#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <tuple>


static const int32 kMaxNameBytes = 200;


BString
Album::MatchDescription() const
{
	BString text;
	if (guess)
		text = "Possible match (disc length only)";
	const BString* parts[] = { &country, &releaseDate, &label, &catalog, &barcode };
	for (const BString* part : parts) {
		if (part->IsEmpty())
			continue;
		if (!text.IsEmpty())
			text << " · ";
		text << *part;
	}
	return text;
}


// digits without leading zeros, so 12 and 13 digit forms of a barcode agree
static BString
BarcodeDigits(const BString& barcode)
{
	BString digits;
	for (int32 i = 0; i < barcode.Length(); i++) {
		if (isdigit((unsigned char)barcode[i]) && (barcode[i] != '0' || !digits.IsEmpty()))
			digits.Append(barcode[i], 1);
	}
	return digits;
}


void
RankReleases(std::vector<Album>& releases, const BString& country, const BString& discBarcode)
{
	const BString wanted = BarcodeDigits(discBarcode);
	for (Album& album : releases)
		album.barcodeMatch = !wanted.IsEmpty() && BarcodeDigits(album.barcode) == wanted;

	// what sorts higher comes first
	auto rank = [&](const Album& album) {
		// "XW" is a release for the whole world
		int place = !country.IsEmpty() && album.country == country ? 2
			: album.country == "XW" ? 1 : 0;
		int details = 0;
		for (const BString* detail : { &album.label, &album.catalog, &album.barcode,
				&album.releaseDate })
			details += detail->IsEmpty() ? 0 : 1;
		details += album.official ? 1 : 0;
		return std::make_tuple(place, details);
	};
	// dates are "1994-07-26", or less of it; one with none can't be called earliest
	auto date = [](const Album& album) {
		return album.releaseDate.IsEmpty() ? BString("9999") : album.releaseDate;
	};
	std::stable_sort(releases.begin(), releases.end(),
		[&](const Album& a, const Album& b) {
			if (a.barcodeMatch != b.barcodeMatch)
				return a.barcodeMatch;
			if (a.exactDisc != b.exactDisc)
				return a.exactDisc;
			if (date(a) != date(b))
				return date(a) < date(b);
			return rank(a) > rank(b);
		});
}


BString
PlainPunctuation(BString text)
{
	// each string lists the characters, a space apart, that become the first one
	static const struct {
		const char* plain;
		const char* fancy;
	} kPunctuation[] = {
		{ "-", "‐ ‑ ‒ – — ― −" },
		{ "'", "‘ ’ ‚ ‛ ′ ʼ ´ ‹ ›" },
		{ "\"", "“ ” „ ‟ ″ « »" },
		{ "...", "…" },
		{ "/", "⁄ ∕" },
	};
	for (const auto& group : kPunctuation) {
		BString list(group.fancy);
		int32 start = 0;
		while (start < list.Length()) {
			int32 end = list.FindFirst(' ', start);
			if (end < 0)
				end = list.Length();
			BString fancy;
			list.CopyInto(fancy, start, end - start);
			text.ReplaceAll(fancy.String(), group.plain);
			start = end + 1;
		}
	}
	// no-break, typographic and ideographic spaces
	for (const char* space : { "\xc2\xa0", "\xe2\x80\x82", "\xe2\x80\x83", "\xe2\x80\x84",
			"\xe2\x80\x85", "\xe2\x80\x86", "\xe2\x80\x87", "\xe2\x80\x88", "\xe2\x80\x89",
			"\xe2\x80\x8a", "\xe2\x80\xaf", "\xe3\x80\x80" })
		text.ReplaceAll(space, " ");
	// invisible ones that would still stop a match
	for (const char* invisible : { "\xe2\x80\x8b", "\xef\xbb\xbf", "\xc2\xad" })
		text.RemoveAll(invisible);
	return text;
}


BString
SafeName(const BString& name, bool portable)
{
	BString safe(name);
	safe.ReplaceAll("/", "-");
	for (int32 i = 0; i < safe.Length(); i++) {
		if ((uint8)safe[i] < 32)
			safe.SetByteAt(i, ' ');
	}
	if (portable) {
		for (const char* c = "\\:*?\"<>|"; *c != '\0'; c++)
			safe.ReplaceAll(BString().Append(*c, 1).String(), "_");
	}
	safe.Trim();
	if (safe.StartsWith("."))
		safe.SetByteAt(0, '_');

	if (safe.Length() > kMaxNameBytes) {
		int32 end = kMaxNameBytes;
		// don't split a UTF-8 sequence
		while (end > 0 && ((uint8)safe[end] & 0xc0) == 0x80)
			end--;
		safe.Truncate(end);
		safe.Trim();
	}
	if (portable) {
		while (safe.EndsWith("."))
			safe.Truncate(safe.Length() - 1);
	}
	if (safe.IsEmpty())
		safe = "Unknown";
	return safe;
}


bool
HasHiddenTrack(const std::vector<Track>& tracks)
{
	return !tracks.empty() && tracks.front().number == 0;
}


void
AudioRange(const std::vector<Track>& tracks, int32& start, int32& end)
{
	// unless the disc opens with data, audio starts 2 seconds in, even where
	// track 1 starts a little later
	start = tracks.front().number <= 1 ? 150 : tracks.front().startFrame;
	end = tracks.back().startFrame + tracks.back().frames;
}


bool
IsUsablePattern(const char* pattern)
{
	BString text(pattern);
	text.Trim();
	int32 slash = text.FindLast('/');
	return slash > 0 && !text.StartsWith("/") && text.FindFirst("{track}", slash) >= 0;
}


// Takes a tag with nothing to show out of a name, along with brackets it leaves
// empty and the punctuation that set it off. The mark stands where the tag was.
static void
DropEmpty(BString& name)
{
	for (int32 open = name.Length() - 1; open >= 0; open--) {
		char first = name[open];
		if (first != '(' && first != '[')
			continue;
		int32 end = open + 1;
		bool marked = false;
		while (end < name.Length() && strchr("\x01 ,;-", name[end]) != NULL)
			marked |= name[end++] == '\x01';
		if (marked && end < name.Length() && name[end] == (first == '(' ? ')' : ']')) {
			name.Remove(open, end - open + 1);
			name.Insert("\x01", open);
		}
	}
	for (const char* gone : { ", \x01", "\x01, ", " - \x01", "\x01 - ", " \x01", "\x01 ",
			"\x01" })
		name.RemoveAll(gone);
}


// one folder or file name; values go in last, so their own punctuation stays
static BString
Expand(const BString& part, const Album& album, const Track& track, bool discInTrack)
{
	// in sets of ten discs or more they're all two digits, so they sort in order
	BString disc;
	disc.SetToFormat("%0*" B_PRId32, std::max(album.disc, album.discCount) >= 10 ? 2 : 1,
		album.disc);
	BString number;
	number.SetToFormat("%02" B_PRId32, track.number);
	if (discInTrack)
		number.Prepend(BString(disc) << "-");
	BString length;
	if (track.length > 0) {
		int32 seconds = (track.length + 500000) / 1000000;
		length.SetToFormat("%" B_PRId32 "m%02" B_PRId32 "s", seconds / 60, seconds % 60);
	}
	BString releaseYear(album.releaseDate);
	releaseYear.Truncate(std::min(releaseYear.Length(), (int32)4));

	const struct { const char* tag; BString value; } tags[] = {
		{ "{album artist}", album.artist }, { "{album}", album.title },
		{ "{year}", album.year }, { "{genre}", album.genre }, { "{disc}", disc },
		{ "{track}", number }, { "{title}", track.title },
		{ "{artist}", track.artist.IsEmpty() ? album.artist : track.artist },
		{ "{composer}", track.composer }, { "{length}", length }, { "{isrc}", track.isrc },
		{ "{release date}", album.releaseDate }, { "{release year}", releaseYear },
		{ "{label}", album.label }, { "{catalog}", album.catalog },
		{ "{country}", album.country }, { "{barcode}", album.barcode }
	};

	BString pattern(part);
	for (const auto& entry : tags) {
		if (entry.value.IsEmpty())
			pattern.ReplaceAll(entry.tag, "\x01");
	}
	DropEmpty(pattern);

	BString name;
	for (int32 i = 0; i < pattern.Length();) {
		bool found = false;
		for (const auto& entry : tags) {
			if (strncmp(pattern.String() + i, entry.tag, strlen(entry.tag)) == 0) {
				name << entry.value;
				i += strlen(entry.tag);
				found = true;
				break;
			}
		}
		if (!found)
			name.Append(pattern.String() + i++, 1);
	}
	return name;
}


BString
RelativePath(const Album& album, const Track& track, const char* extension, bool portable,
	const NamePatterns& patterns)
{
	const NamePatterns standard;
	BString pattern(album.compilation ? patterns.compilation : patterns.album);
	if (!IsUsablePattern(pattern))
		pattern = album.compilation ? standard.compilation : standard.album;
	pattern.Trim();

	// the disc is already in the name if the pattern puts it there
	bool discInTrack = album.discCount > 1 && pattern.FindFirst("{disc}") < 0;

	BString path;
	int32 start = 0;
	int32 slash;
	while ((slash = pattern.FindFirst('/', start)) >= 0) {
		BString part;
		pattern.CopyInto(part, start, slash - start);
		if (!part.IsEmpty())
			path << SafeName(Expand(part, album, track, discInTrack), portable) << "/";
		start = slash + 1;
	}
	BString file;
	pattern.CopyInto(file, start, pattern.Length() - start);
	// leave room for the extension and the temporary suffix
	path << SafeName(Expand(file, album, track, discInTrack), portable) << "." << extension;
	return path;
}
