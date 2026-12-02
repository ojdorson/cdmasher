#ifndef RIPPER_H
#define RIPPER_H


#include <Message.h>
#include <Messenger.h>

#include <atomic>

#include "Album.h"


enum Format {
	FORMAT_MP3 = 0,
	FORMAT_FLAC,
	FORMAT_ALAC,
	// later additions go last: saved settings count by position
	FORMAT_AAC,
	FORMAT_VORBIS,
	FORMAT_OPUS,
	FORMAT_COUNT
};


struct Output {
	Format	format = FORMAT_MP3;
	BString	folder;
	BString	quality;	// encoder arguments for lossy formats, otherwise unused
};


struct RipJob {
	Album	album;
	std::vector<Output> outputs;
	BString	coverPath;	// original image, may be empty
	// embedded sizes: 0 keeps the original, -1 embeds nothing
	int32	mp3CoverEdge = 600;	// every lossy format
	int32	losslessCoverEdge = 1200;
	bool	saveCover = false;	// the original, as a file in each album folder
	bool	id3v1 = false;
	bool	replace = false;
	BMessage layout;			// for new album folders, may be empty
	int32	workers = 0;		// encoding threads; 0 picks a number for this machine
	BString	device;				// the drive's raw device
	bool	directRead = false;	// read from it rather than through cdda-fs
	int32	readOffset = 0;		// the drive's correction in samples, not for cdda-fs
	BString	discID;				// these three are only for the rip log
	BString	driveName;
	BString	offsetSource;
	bool	careful = false;	// read through cdparanoia and flag what stays doubtful
	bool	warmUp = false;		// read ahead of the first track, to wake a drive that was idle
	bool	cueSheet = false;	// write a cue sheet in each album folder
	bool	albumLog = false;	// and a short rip log
};


// Sent to the job's target while ripping. Several tracks are in progress at once.
// "track" index, "status" string, "done" float for the whole job, "summary" string,
// and the speed records so far: "read speed" double in bytes per second, and
// "encode speed" double in times playback with its "encode format" int32.
// "reading index" is the track being read, or -1, with "read part" of it done (0 to
// 1) and "reading done" once the whole disc has been read. For live display: "reading now", "latest encode" with "latest format", "active encoders".
const uint32 kMsgRipProgress = 'rPrg';
// "ok", "failed", "skipped" counts, "uncertain" tracks, "troubled" (indexes of
// tracks ordinary reading struggled with), "problem" (indexes of tracks that failed
// or stayed uncertain), "saved" paths of files written and checked, in track order,
// with each one's "saved format", "report", the speed records, and "elapsed", "reading" and
// "encoding" times in microseconds (encoding is added up across the workers)
const uint32 kMsgRipFinished = 'rFin';

const char* Extension(Format format);
const char* FormatName(Format format);
bool IsLossy(Format format);
BString OutputPath(const Album& album, const Track& track, const Output& output);

// The bytes a cover takes inside each file at the given size (0 for the
// original), or -1 if it can't be prepared. Converting takes a moment.
off_t EmbeddedCoverSize(const BString& cover, int32 edge);

// Whether any job is running, so nothing else takes the drive meanwhile.
bool RipInProgress();

// Reads the disc on the calling thread, one track at a time, while worker threads
// encode and check the tracks already read. Returns when all of it is done.
void RunRipJob(const RipJob& job, const BMessenger& target, const std::atomic<bool>& cancel);


#endif
