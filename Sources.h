#ifndef SOURCES_H
#define SOURCES_H


#include "Disc.h"


// Where details about a disc can come from. Saved settings use these numbers.
enum LookupSource {
	SOURCE_MUSICBRAINZ = 0,
	SOURCE_GNUDB,
	SOURCE_CDTEXT,
	SOURCE_DISC,		// what Haiku itself shows for the disc
	SOURCE_DISCOGS,		// needs the token; searched by barcode or names
	SOURCE_COUNT
};

// Not a lookup, so outside SOURCE_COUNT (preferences and scripting list only lookups): the
// person's own edits, kept from an earlier rip of the disc.
const int32 SOURCE_SAVED = SOURCE_COUNT;


const char* SourceName(int32 source);

// gnudb wants every request to carry its user's own address.
bool ValidEmail(const BString& email);
// B_ENTRY_NOT_FOUND means gnudb answered but knows no match; B_NOT_ALLOWED
// that it turned the request away.
status_t LookUpGnudb(const Disc& disc, const BString& email, std::vector<Album>& matches);
// Reads the text some discs carry. B_ENTRY_NOT_FOUND if this one has none.
status_t ReadCDText(const Disc& disc, std::vector<Album>& matches);

// The barcode (media catalog number) some discs store; empty if none.
BString ReadDiscBarcode(const Disc& disc);
BString ParseBarcode(const uint8* data, size_t length);

// Fills album, a copy of what's known about the disc, from a gnudb (xmcd) entry
// or from CD-Text's 18 byte packs. False if there were no titles.
bool ParseXmcd(const BString& entry, int32 firstTrack, Album& album);
bool ParseCDText(const uint8* packs, size_t length, Album& album);


// The sources in the order they are listed, best first; the numbers above are saved and stay.
extern const int32 kSourceOrder[SOURCE_COUNT];
int32 SourceMenuPosition(int32 source);

#endif
