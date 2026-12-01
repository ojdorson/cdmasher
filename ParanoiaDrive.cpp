// Stands in for cdparanoia's interface library, so the unmodified paranoia code
// can read through our own functions.

#include "ParanoiaDrive.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
// the C header has a member named "private"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wwrite-strings"
#pragma GCC diagnostic ignored "-Wunused-variable"
#define private privateData
#include "cdparanoia/interface/cdda_interface.h"
#undef private
#pragma GCC diagnostic pop
}


struct Backing {
	AudioSource*						source;
	const std::atomic<bool>*	cancel;
	std::vector<int16>			discard;
};


static Backing&
BackingOf(cdrom_drive* drive)
{
	return *static_cast<Backing*>(drive->reserved);
}


cdrom_drive*
OpenParanoiaDrive(AudioSource& source, const AudioLayout& layout, const std::atomic<bool>& cancel)
{
	cdrom_drive* drive = static_cast<cdrom_drive*>(calloc(1, sizeof(cdrom_drive)));
	drive->opened = 1;
	drive->nsectors = 27;
	drive->tracks = layout.trackStarts.size();
	for (int i = 0; i < drive->tracks; i++) {
		drive->disc_toc[i].bTrack = i + 1;
		drive->disc_toc[i].dwStartSector = layout.trackStarts[i];
	}
	drive->disc_toc[drive->tracks].bTrack = 0xaa;
	drive->disc_toc[drive->tracks].dwStartSector = layout.end;
	drive->reserved = new Backing{ &source, &cancel, {} };
	return drive;
}


void
CloseParanoiaDrive(cdrom_drive* drive)
{
	delete &BackingOf(drive);
	free(drive);
}


extern "C" {

long
cdda_read_timed(cdrom_drive* drive, void* buffer, long sector, long count, int* milliseconds)
{
	Backing& backing = BackingOf(drive);
	if (milliseconds != NULL)
		*milliseconds = -1;
	if (*backing.cancel) {
		errno = ENOMEDIUM;
		return -1;
	}
	if (count > drive->nsectors)
		count = drive->nsectors;
	if (count <= 0)
		return 0;

	// paranoia reads without a buffer to move the drive away from cached audio
	int16* target = static_cast<int16*>(buffer);
	if (target == NULL) {
		backing.discard.resize(count * 1176);
		target = backing.discard.data();
	}
	long result = backing.source->Read(target, sector, count);
	if (milliseconds != NULL)
		*milliseconds = backing.source->LastMilliseconds();
	return result;
}


long
cdda_read(cdrom_drive* drive, void* buffer, long sector, long count)
{
	return cdda_read_timed(drive, buffer, sector, count, NULL);
}


long
cdda_tracks(cdrom_drive* drive)
{
	return drive->tracks;
}


int
cdda_track_audiop(cdrom_drive* drive, int track)
{
	// only audio tracks are listed in the layout
	return track >= 1 && track <= drive->tracks ? 1 : 0;
}


long
cdda_track_firstsector(cdrom_drive* drive, int track)
{
	if (track < 1 || track > drive->tracks)
		return -401;
	return drive->disc_toc[track - 1].dwStartSector;
}


long
cdda_track_lastsector(cdrom_drive* drive, int track)
{
	if (track < 1 || track > drive->tracks)
		return -401;
	return drive->disc_toc[track].dwStartSector - 1;
}


long
cdda_disc_firstsector(cdrom_drive* drive)
{
	return drive->disc_toc[0].dwStartSector;
}


long
cdda_disc_lastsector(cdrom_drive* drive)
{
	return drive->disc_toc[drive->tracks].dwStartSector - 1;
}


int
cdda_sector_gettrack(cdrom_drive* drive, long sector)
{
	if (sector < drive->disc_toc[0].dwStartSector)
		return 0;
	for (int i = 0; i < drive->tracks; i++) {
		if (sector < drive->disc_toc[i + 1].dwStartSector)
			return i + 1;
	}
	return -1;
}

}	// extern "C"
