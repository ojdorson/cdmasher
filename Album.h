#ifndef ALBUM_H
#define ALBUM_H


#include <String.h>

#include <vector>


struct Track {
	int32	number = 0;
	BString	title;
	BString	artist;
	BString	composer;
	BString	isrc;
	BString	recordingID;	// MusicBrainz
	BString	trackID;		// the track on this release
	BString	artistID;
	bigtime_t length = 0;
	BString	path;
	int32	startFrame = 0;	// on the disc, as in its table of contents
	int32	frames = 0;
	bool	selected = true;
};


// How new files are named within a format's folder, such as
// "{album artist}/{album}/{track} - {title}"
struct NamePatterns {
	BString	album = "{album artist}/{album}/{track} - {title}";
	BString	compilation = "Compilations/{album}/{track} - {artist} - {title}";
};


struct Album {
	BString	artist;
	BString	title;
	BString	year;			// original release year
	BString	releaseDate;	// date of this pressing
	BString	genre;
	BString	sourcedGenre;	// what the source said, when the genre list changed it
	BString	country;
	BString	label;
	BString	catalog;
	BString	barcode;
	BString	releaseID;
	BString	releaseGroupID;
	BString	artistID;		// of the album artist
	int32	disc = 1;
	int32	discCount = 1;
	bool	compilation = false;
	bool	hasCover = false;
	// how a release was matched, for ranking
	bool	exactDisc = false;		// lists this disc's ID
	bool	official = false;
	bool	barcodeMatch = false;	// has the barcode stored on the disc
	bool	guess = false;			// matched on the disc's length alone, which many discs share
	std::vector<Track> tracks;

	BString	MatchDescription() const;
};


// Audio hidden ahead of track 1 is listed first, as track 0. It has no file in
// Haiku's CD file system, so it can only be read straight from the drive.
bool HasHiddenTrack(const std::vector<Track>& tracks);
// The frames holding audio, from start up to but not including end.
void AudioRange(const std::vector<Track>& tracks, int32& start, int32& end);

// Puts the release to offer first: one with the barcode stored on the disc, then
// an exact disc ID, and then the earliest, as the album first came out. The
// person's country and the fullest details settle ties; equal ones keep their
// order. None of this proves which copy someone owns.
void RankReleases(std::vector<Album>& releases, const BString& country,
	const BString& discBarcode);

// Looked-up names often have typographic punctuation, so typing one wouldn't find
// it. This swaps in what's on a keyboard. Letters, accented or not, are kept.
BString PlainPunctuation(BString text);

BString SafeName(const BString& name, bool portable);
// A pattern needs a folder, and {track} in the file name so tracks can't collide.
bool IsUsablePattern(const char* pattern);
// An unusable pattern is replaced by the standard one.
BString RelativePath(const Album& album, const Track& track, const char* extension,
	bool portable, const NamePatterns& patterns);


#endif
