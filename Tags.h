#ifndef TAGS_H
#define TAGS_H


#include "Ripper.h"


// Adds what the encoder can't write: the extra fields in MP4 files, and all the
// tags and the cover (may be empty) in Ogg Vorbis and Opus files. Other formats
// need nothing and are left alone. The audio isn't touched.
bool WriteExtraTags(const BString& path, const Album& album, const Track& track,
	int32 trackTotal, Format format, const BString& cover);


#endif
