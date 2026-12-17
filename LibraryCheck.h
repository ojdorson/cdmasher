#ifndef LIBRARY_CHECK_H
#define LIBRARY_CHECK_H


#include <String.h>
#include <SupportDefs.h>

#include <map>
#include <set>
#include <vector>


// What the library already holds of a disc: the tracks, which of them a database or several
// drives vouched for, the formats and where they are.
struct LibraryReport {
	std::set<int32>		tracks;			// track numbers found
	std::set<int32>		verified;		// those that verified
	std::set<BString>	formats;		// the file extensions found, in lower case: "m4a", "mp3"
	std::map<BString, std::set<int32> >	inFormat;		// the tracks found, by extension
	std::map<BString, std::set<int32> >	goodInFormat;	// and those of them that verified
	BString				folder;			// the first album folder found

	bool	Found() const { return !tracks.empty(); }
	bool	Perfect(int32 total) const { return total > 0 && (int32)verified.size() >= total; }
};

// Looks on every drive that has the index for files ripped from this disc (by its disc ID), and
// in the folders given, where a file may have no disc ID if another program wrote it.
LibraryReport CheckLibrary(const BString& discID, const std::vector<BString>& albumFolders);


#endif
