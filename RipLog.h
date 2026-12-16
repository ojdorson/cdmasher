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


// what a database made of a track
enum {
	CHECK_NOT_CHECKED = 0,
	CHECK_NO_RESULTS,		// the database has nothing for the disc
	CHECK_NO_MATCH,			// it has entries and none match
	CHECK_VERIFIED
};


struct TrackLog {
	int32					arCheck = CHECK_NOT_CHECKED;
	int32					ctdbCheck = CHECK_NOT_CHECKED;
	BString					method;		// how the audio was read
	bool					hasCRC = false;
	uint32					crc = 0;	// CRC-32 of the samples as read
	int32					arConfidence = -1;	// of the best AccurateRip match, if any
	bool					arMismatch = false;
	int32					ctdbConfidence = -1;	// of the CTDB entries that agree, if any
	BString					ctdb;		// what CTDB made of it, if asked
	int32					repairedSectors = 0;	// mended with the CTDB recovery data
	int32					drivesAgree = 0;	// drives that read it identically, when no database could say
	BString					accurate;	// what AccurateRip made of it, if asked
	double					waited = 0;		// seconds spent waiting for an encoder
	double					gap = -1;		// since the previous track's read ended
	double					readTime = 0;	// seconds reading this track
	std::vector<LogFile>	files;
};


// The CRC-32 (as zip and most rippers use it) of a WAV file's samples.
bool SamplesCRC(const BString& wav, uint32& crc);
// The same over the samples left after dropping some bytes at the start and at the end.
bool SamplesCRCTrimmed(const BString& wav, int64 skipStart, int64 skipEnd, uint32& crc);

// Where the full log of each rip is kept, in the user's cache.
BString RipLogFolder();
// Clears logs from the cache: 30 days for a rip without trouble, a year for one with.
void PruneRipLogs();

// Writes the full log of the rip to the cache and, if the job asks for them, a short
// log and a cue sheet in every album folder it wrote to. notes holds the report
// lines for each track. A short log is never replaced; a cue sheet is. Returns
// false if anything couldn't be written.
bool WriteRipLogs(const RipJob& job, const std::vector<TrackLog>& tracks,
	const std::vector<BString>& notes, time_t started, bool canceled,
	const BString& image = BString(), const BString& discNotes = BString());
// image describes the whole-disc image, when one was made or tried


#endif
