// libcdio-paranoia reads through a function in its drive structure, which is pointed
// here at one of our own sources. Haiku has no libcdio driver for audio drives, but
// the library also asks a CdIo_t for the track numbers, so one is made from a
// cue sheet that only lists the tracks. The real sector positions are ours.

#include "ParanoiaDrive.h"

#include <FindDirectory.h>
#include <Path.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <cdio/cdio.h>
#include <cdio/paranoia/cdda.h>


struct Backing {
	cdrom_drive_t				drive;		// first, so one pointer serves for both
	AudioSource*				source;
	const std::atomic<bool>*	cancel;
	std::vector<int16>			discard;
};


static long
ReadAudio(cdrom_drive_t* drive, void* buffer, lsn_t sector, long count)
{
	Backing& backing = *reinterpret_cast<Backing*>(drive);
	drive->last_milliseconds = -1;
	if (*backing.cancel) {
		errno = ENODEV;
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
	drive->last_milliseconds = backing.source->LastMilliseconds();
	return result;
}


// The cue sheet is read when it's opened, so the files can go straight away.
static CdIo_t*
OpenTrackList(int tracks)
{
	BPath folder;
	if (find_directory(B_SYSTEM_TEMP_DIRECTORY, &folder) != B_OK)
		return NULL;
	char base[B_PATH_NAME_LENGTH];
	snprintf(base, sizeof(base), "%s/cdmasher-%d-%d", folder.Path(), (int)getpid(),
		(int)find_thread(NULL));
	char bin[B_PATH_NAME_LENGTH + 8];
	char cue[B_PATH_NAME_LENGTH + 8];
	snprintf(bin, sizeof(bin), "%s.bin", base);
	snprintf(cue, sizeof(cue), "%s.cue", base);

	FILE* file = fopen(bin, "wb");
	if (file == NULL)
		return NULL;
	char sector[2352] = {};
	fwrite(sector, 1, sizeof(sector), file);
	fclose(file);
	file = fopen(cue, "w");
	if (file == NULL) {
		unlink(bin);
		return NULL;
	}
	fprintf(file, "FILE \"%s\" BINARY\n", bin);
	for (int i = 1; i <= tracks; i++)
		fprintf(file, "TRACK %02d AUDIO\n INDEX 01 00:00:00\n", i);
	fclose(file);

	CdIo_t* list = cdio_open_cue(cue);
	unlink(cue);
	unlink(bin);
	return list;
}


cdrom_drive_t*
OpenParanoiaDrive(AudioSource& source, const AudioLayout& layout, const std::atomic<bool>& cancel)
{
	CdIo_t* list = OpenTrackList(layout.trackStarts.size());
	if (list == NULL)
		return NULL;
	Backing* backing = new Backing();
	cdrom_drive_t* drive = &backing->drive;
	memset(drive, 0, sizeof(*drive));
	drive->p_cdio = list;
	backing->source = &source;
	backing->cancel = &cancel;
	drive->opened = 1;
	drive->nsectors = 27;
	drive->bigendianp = 0;
	drive->tracks = layout.trackStarts.size();
	for (int i = 0; i < drive->tracks; i++) {
		drive->disc_toc[i].bTrack = i + 1;
		drive->disc_toc[i].dwStartSector = layout.trackStarts[i];
	}
	drive->disc_toc[drive->tracks].bTrack = 0xaa;
	drive->disc_toc[drive->tracks].dwStartSector = layout.end;
	drive->audio_first_sector = layout.trackStarts.front();
	drive->audio_last_sector = layout.end - 1;
	drive->read_audio = ReadAudio;
	return drive;
}


void
CloseParanoiaDrive(cdrom_drive_t* drive)
{
	cdio_destroy(drive->p_cdio);
	delete reinterpret_cast<Backing*>(drive);
}
