#ifndef RIP_LOG_H
#define RIP_LOG_H


#include <vector>

#include "Ripper.h"


struct LogFile {
	BString	path;
	Format	format = FORMAT_MP3;
	BString	result;
	bool	attempted = false;	// false when an existing file was kept
};


struct TrackLog {
	BString					method;		// how the audio was read
	bool					hasCRC = false;
	uint32					crc = 0;	// CRC-32 of the samples as read
	std::vector<LogFile>	files;
};


// The CRC-32 (as zip and most rippers use it) of a WAV file's samples.
bool SamplesCRC(const BString& wav, uint32& crc);

// Writes a text log into every album folder this rip tried to write to, listing
// the files there. notes holds the report lines for each track. An earlier log
// is never replaced. Returns false if any log couldn't be written.
bool WriteRipLogs(const RipJob& job, const std::vector<TrackLog>& tracks,
	const std::vector<BString>& notes, time_t started, bool canceled);


#endif
