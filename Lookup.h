#ifndef LOOKUP_H
#define LOOKUP_H


#include "Disc.h"


// Asks MusicBrainz for releases matching the disc. B_ENTRY_NOT_FOUND means the
// service answered but knows no match.
status_t LookUpReleases(const Disc& disc, std::vector<Album>& releases);

// One MusicBrainz release, as chosen by hand, made into an album for this disc.
status_t LookUpReleaseByID(const Disc& disc, const BString& releaseID, Album& album);

// A release found by searching MusicBrainz for names, for the disc's owner to choose from.
struct NameHit {
	BString		releaseID;
	BString		artist;
	BString		title;
	BString		date;
	BString		country;
	int32		tracks = 0;
	bigtime_t	length = 0;			// of the track in that release, when the search says
	bool		fits = false;		// about as long as the disc
	bool		sameCount = false;	// as many tracks as the disc
	bool		discogs = false;	// from Discogs; releaseID is then "discogs:" and its number
};

// Searches by artist and album or track title. For a disc of a few tracks it searches
// recordings, so the length of the track in each release can say which release is likely: it
// fits when it is within a few seconds of the disc's track in that place. The lengths are the
// disc's tracks. B_ENTRY_NOT_FOUND if nothing.
status_t SearchByName(const BString& artist, const BString& title, int32 trackCount,
	const std::vector<bigtime_t>& discTracks, std::vector<NameHit>& hits);

// Looks Discogs up by barcode, or else by artist and album, for releases with this
// many tracks. Needs the token; B_NOT_ALLOWED without it. Details only, no disc ID.
status_t LookUpDiscogs(const BString& artist, const BString& title, const BString& barcode,
	int32 trackCount, const std::vector<bigtime_t>& lengths, std::vector<Album>& matches);

// Searches Discogs by artist and album or track title. Details only: it doesn't say how long
// the tracks are. B_NOT_ALLOWED without the token, B_ENTRY_NOT_FOUND if nothing.
status_t SearchDiscogsByName(const BString& artist, const BString& title,
	std::vector<NameHit>& hits);

// One Discogs release, as chosen by hand, made into an album for a disc of this many tracks.
status_t LookUpDiscogsByID(const BString& id, int32 trackCount,
	const std::vector<bigtime_t>& lengths, Album& album);

// Fills in composers and ISRCs for one disc of a release.
// Puts the releases in the order to offer them, for this disc's barcode (if it has one) and the
// user's country. LookUpReleases does it without the barcode when that isn't known yet.
void RankByDisc(std::vector<Album>& releases, const BString& barcode);

status_t FetchCredits(const BString& releaseID, int32 disc, std::vector<Track>& tracks);
// The titles (with year) of the releases MusicBrainz lists a recording on, one for each album.
status_t FindReleasesOfRecording(const BString& recordingID, std::vector<BString>& releases);

// Fetches a cover, at its original size, into the cache. The ID is a MusicBrainz
// release, or a web address from FindCoverURLs().
status_t FetchCover(const BString& releaseID, BString& path);
// The width and height of a JPEG or PNG file, read from its header.
bool CoverPixelSize(const BString& path, int32& width, int32& height);

// A cover found on another service: the address of the largest picture, and a line
// saying where it came from.
struct CoverHit {
	BString	url;
	BString	label;
};

struct CoverHits {
	std::vector<CoverHit>	itunes;
	std::vector<CoverHit>	deezer;
	std::vector<CoverHit>	discogs;
};

// Looks for covers of an album on iTunes, Deezer and Discogs (which needs its token).
// Only the artist and album names are sent.
CoverHits FindCovers(const BString& artist, const BString& album, bool iTunes, bool deezer,
	bool discogs);

// The token Discogs requires, from the user's account settings there.
void SetDiscogsToken(const BString& token);
// Whether Discogs can be asked: a token was entered, or the app has its own key.
bool DiscogsReady();
// Whether this build carries the app's own key, so people needn't bring a token.
bool DiscogsHasOwnKey();


#endif
