#ifndef PARANOIA_DRIVE_H
#define PARANOIA_DRIVE_H


#include <OS.h>

#include <atomic>
#include <vector>


// Where the paranoia library gets audio from. Sectors count from 0 at the start
// of the disc's audio (2 seconds after the start of the disc).
class AudioSource {
public:
	virtual					~AudioSource() {}
	// returns the sectors read, or -1 with errno set; ENODEV gives up at once
	virtual	long			Read(int16* buffer, long sector, long count) = 0;
	virtual	int				LastMilliseconds() const = 0;
};


struct AudioLayout {
	std::vector<long>	trackStarts;
	long				end = 0;		// one past the last audio sector
};


// Makes libcdio-paranoia read from source instead of a drive of its own. Setting cancel makes
// the next read report a missing disc, which paranoia gives up on at once.
struct cdrom_drive_s* OpenParanoiaDrive(AudioSource& source, const AudioLayout& layout,
	const std::atomic<bool>& cancel);
void CloseParanoiaDrive(struct cdrom_drive_s* drive);


#endif
