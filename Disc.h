#ifndef DISC_H
#define DISC_H


#include "Album.h"


struct Disc {
	BString	mountPoint;
	BString	device;		// the drive's raw device
	BString	id;			// MusicBrainz disc ID
	BString	toc;		// "first+last+leadout+offsets", for fuzzy lookups
	int32	firstTrack = 1;
	std::vector<uint32> offsets;	// frame of each track number; 0 is the lead-out
	Album	info;		// what Haiku itself knows about the disc
};


// Looks for a mounted audio CD.
status_t FindDisc(Disc& disc);

// Unmounts and ejects the disc, unless something else is still using it.
status_t EjectDisc(const Disc& disc);


#endif
