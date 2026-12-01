#include "Album.h"

#include <ctype.h>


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
