#ifndef LOOKUP_H
#define LOOKUP_H


#include "Disc.h"


// Asks MusicBrainz for releases matching the disc. B_ENTRY_NOT_FOUND means the
// service answered but knows no match.
status_t LookUpReleases(const Disc& disc, std::vector<Album>& releases);

// Fills in composers and ISRCs for one disc of a release.
status_t FetchCredits(const BString& releaseID, int32 disc, std::vector<Track>& tracks);

// Fetches a release's front cover, at its original size, into the cache.
status_t FetchCover(const BString& releaseID, BString& path);


#endif
