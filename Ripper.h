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
	// the whole disc as one FLAC file with a cue sheet, not a format of single tracks
	FORMAT_IMAGE,
	// uncompressed copies: the ripped audio as it is, with tags in an ID3v2 chunk
	FORMAT_WAV,
	FORMAT_COUNT
};


struct Output {
	Format	format = FORMAT_MP3;
	BString	folder;
	BString	quality;	// encoder arguments for lossy formats, otherwise unused
	NamePatterns names;
};


// An encode that failed, with the audio kept so it can be tried again without the disc.
struct RetryEntry {
	int32	index = 0;			// track
	Format	format = FORMAT_MP3;
	BString	wav;
	int64	length = 0;
	uint64	hash = 0;
	BString	method;				// how it was read, for the log and attributes
	int64	crc = -1;			// -1 when unknown
	int32	arConfidence = -1;
	bool	arMismatch = false;
	int32	ctdbConfidence = -1;
	bool	uncertain = false;
};


struct RipJob {
	Album	album;
	std::vector<Output> outputs;
	BString	coverPath;	// original image, may be empty
	// embedded sizes: 0 keeps the original, -1 embeds nothing
	int32	mp3CoverEdge = 600;	// every lossy format
	int32	losslessCoverEdge = 1200;
	bool	saveCover = false;	// the original, as a file in each album folder
	BString	coverName = "cover";	// that file's name, without the extension
	int32	coverQuality = 95;	// JPEG percent, for covers that are converted
	int32	coverMaxKB = 0;		// embedded covers are shrunk to fit; 0 for no limit
	bool	id3v1 = false;
	bool	replace = false;
	BMessage layout;			// for new album folders, may be empty
	int32	workers = 0;		// encoding threads; 0 picks a number for this machine
	BString	device;				// the drive's raw device
	bool	directRead = false;	// read from it rather than through cdda-fs
	int32	readOffset = 0;		// the drive's correction in samples, not for cdda-fs
	std::vector<uint32> toc;	// the disc's frames as in Disc::offsets, for AccurateRip
	int32	firstTrack = 1;
	uint32	cddbID = 0;
	BString	discID;				// these three are only for the rip log
	BString	driveName;
	BString	offsetSource;
	bool	careful = false;	// read through cdparanoia and flag what stays doubtful
	bool	recover = false;	// read again and again, settling what the reads disagree on
	int32	readSpeed = 0;		// times playback speed to set the drive to; 0 leaves its default
	bool	warmUp = false;		// read ahead of the first track, to wake a drive that was idle
	bool	cueSheet = false;	// write a cue sheet in each album folder
	bool	albumLog = false;	// and a short rip log
	bool	checkAccurateRip = true;	// compare each track with AccurateRip
	bool	checkCTDB = true;			// and with the CUETools Database
	bool	repairCTDB = true;			// and repair damaged tracks with its recovery data
	bool	bothNames = true;	// attributes under both their Audio: and Media: names
	bool	replayGain = true;	// loudness tags
	bool	extraTags = true;	// identifiers and label details beyond the basics
	bool	keepMetadata = false;	// a file this replaces keeps its tags, cover and attributes
	bool	pressingKnown = false;	// other tracks of this disc are known to verify, or notes about it exist
	std::vector<RetryEntry> retry;	// if not empty, only these are encoded, from the kept audio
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
// "retry" messages (track, format, wav, length, hash, method, crc, ar, armm, uncertain),
// one for each encode that failed and whose audio is kept for another go
const uint32 kMsgRipFinished = 'rFin';

// Deletes the audio kept for retrying failed encodes.
void ForgetRetainedEncodes(const BString& device = BString());

const char* Extension(Format format);
const char* FormatName(Format format);
bool IsLossy(Format format);
BString OutputPath(const Album& album, const Track& track, const Output& output);
// The whole-disc image file for an Output of FORMAT_IMAGE; its cue sheet has the same name
// ending in .cue.
BString ImagePath(const Album& album, const Output& output);

// The bytes a cover takes inside each file at the given size (0 for the
// original), or -1 if it can't be prepared. Converting takes a moment.

// Whether any job is running, so nothing else takes the drive meanwhile.
bool RipInProgress();
// Where audio kept for another try, or prepared for one, lives.
BString RetryWorkFolder();
// Decodes a file in the library into the WAV a retry encodes from, and fills in the entry's
// audio facts (length, hash, CRC-32). The entry's method says where the audio came from.
bool PrepareSubstitute(const BString& source, const BString& wavPath, RetryEntry& entry,
	const std::atomic<bool>& cancel);

// Whether a rip has this drive's controller to itself, because the controller also holds the
// disk the rip writes to. Drives on other controllers aren't held up by it.
bool ControllerHeldByRip(const BString& device);

// Reads the disc on the calling thread, one track at a time, while worker threads
// encode and check the tracks already read. Returns when all of it is done.
void RunRipJob(const RipJob& job, const BMessenger& target, const std::atomic<bool>& cancel);


#endif
