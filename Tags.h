#ifndef TAGS_H
#define TAGS_H


#include "Ripper.h"


// Adds what the encoder can't write: the extra fields in MP4 files, and all the
// tags and the cover (may be empty) in Ogg Vorbis and Opus files. Other formats
// need nothing and are left alone. With identifiers, every format also gets the
// MusicBrainz recording, track and artist IDs and the label, catalog number, barcode and
// country. The audio isn't touched.
typedef std::vector<std::pair<BString, BString> > TagFields;

bool WriteExtraTags(const BString& path, const Album& album, const Track& track,
	int32 trackTotal, Format format, const BString& cover, bool identifiers,
	const TagFields& fields = TagFields());

// Copies the tags and the cover of one file onto another that holds the same music, for
// when a file is replaced and what the user made of the old one should stay. The new
// file keeps its own ReplayGain and disc layout.
bool CarryOverTags(const BString& oldPath, const BString& newPath);

// Adds or replaces fields (such as the album's ReplayGain) in a file already written.
bool AddTagFields(const BString& path, const TagFields& fields);


#endif
