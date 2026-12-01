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
	bigtime_t length = 0;
	BString	path;
	int32	startFrame = 0;	// on the disc, as in its table of contents
	int32	frames = 0;
	bool	selected = true;
};


struct Album {
	BString	artist;
	BString	title;
	BString	year;			// original release year
	BString	releaseDate;	// date of this pressing
	BString	genre;
	BString	country;
	BString	label;
	BString	catalog;
	BString	barcode;
	BString	releaseID;
	BString	releaseGroupID;
	int32	disc = 1;
	int32	discCount = 1;
	bool	compilation = false;
	bool	hasCover = false;
	std::vector<Track> tracks;

	BString	MatchDescription() const;
};


// Audio hidden ahead of track 1 is listed first, as track 0. It has no file in
// Haiku's CD file system, so it can only be read straight from the drive.
bool HasHiddenTrack(const std::vector<Track>& tracks);
// The frames holding audio, from start up to but not including end.
void AudioRange(const std::vector<Track>& tracks, int32& start, int32& end);

BString SafeName(const BString& name, bool portable);
BString RelativePath(const Album& album, const Track& track, const char* extension,
	bool portable);


#endif
