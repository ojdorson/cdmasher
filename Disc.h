#ifndef DISC_H
#define DISC_H


#include "Album.h"


struct Disc {
	BString	mountPoint;
	BString	device;		// the drive's raw device
	BString	driveName;	// from its INQUIRY answer, filled in by the scan (it can take a second)
	BString	id;			// MusicBrainz disc ID
	BString	toc;		// "first+last+leadout+offsets", for fuzzy lookups
	BString	barcode;	// stored on some discs; empty if not read or none
	uint32	cddbID = 0;	// the older disc ID that gnudb uses
	BString	cddbQuery;	// "tracks+offsets+seconds", sent with it
	int32	firstTrack = 1;
	std::vector<uint32> offsets;	// frame of each track number; 0 is the lead-out
	Album	info;		// what Haiku itself knows about the disc
};


// Mounts an audio CD that's in a drive but not mounted. At startup Haiku only
// mounts volumes that were mounted before, which a different disc wasn't.
bool MountAudioCD();

// Looks for a mounted audio CD: the one in the given drive (its raw device), or the first found
// when none is named.
status_t FindDisc(Disc& disc, const BString& device = BString());

// The audio CDs mounted now, as (raw device of the drive, volume name).
std::vector<std::pair<BString, BString>> MountedDiscs();

// Unmounts and ejects the disc, unless something else is still using it.
status_t EjectDisc(const Disc& disc);

// Whether the drive itself says it has no disc (a quick TEST UNIT READY). Some drives never tell
// Haiku that a disc was taken out, which leaves its volume listed.
bool DriveHasNoMedium(const BString& device);


#endif
