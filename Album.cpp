#include "Album.h"

#include <ctype.h>

#include <algorithm>
#include <tuple>


static const int32 kMaxNameBytes = 200;


BString
Album::MatchDescription() const
{
	BString text;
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


BString
RelativePath(const Album& album, const Track& track, const char* extension, bool portable)
{
	BString number;
	if (album.discCount > 1)
		number.SetToFormat("%" B_PRId32 "-%02" B_PRId32, album.disc, track.number);
	else
		number.SetToFormat("%02" B_PRId32, track.number);

	BString file(number);
	file << " - ";
	if (album.compilation)
		file << track.artist << " - ";
	file << track.title;
	// leave room for the extension and the temporary suffix
	file = SafeName(file, portable);
	file << "." << extension;

	BString path(album.compilation ? BString("Compilations") : SafeName(album.artist, portable));
	path << "/" << SafeName(album.title, portable) << "/" << file;
	return path;
}
