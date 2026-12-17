#ifndef RECOVER_H
#define RECOVER_H


#include <String.h>
#include <SupportDefs.h>

#include <atomic>
#include <functional>
#include <map>
#include <set>
#include <vector>


// One reading of a sector and how many reads gave it.
struct Candidate {
	std::vector<uint8>	data;
	int32				count = 0;
};


// What one drive read of a track, in the track's own sectors (the drive's offset applied), so
// the readings of different drives can be put together.
struct AlignedPool {
	int32						blocks = 0;
	std::vector<char>			have;
	std::vector<uint8>			data;	// the reading seen most often, for each sector
	std::vector<uint8>			votes;	// how many reads gave it
	std::map<int32, std::vector<Candidate> >	many;	// sectors read more than one way

	bool Valid() const
	{
		return blocks > 0 && (int32)have.size() == blocks;
	}
};

bool SaveAlignedPool(const AlignedPool& pool, const BString& path);
bool LoadAlignedPool(const BString& path, int32 blocks, AlignedPool& pool);


static const int32 kRecoverFullPasses = 3;	// whole-track reads before the rest
static const int32 kRecoverMostRounds = 12;	// rereads of the sectors in doubt


// What a recovery ended up knowing about a track, in little space: a signature for each sector
// of the copy it kept (a CRC-32 and the sector's share of both AccurateRip checksums, so any
// combination of sectors can be checked without the audio), how many reads backed it, and the
// readings of the few sectors still in doubt, which are the only audio kept.
struct SectorSigs {
	int32						sectors = 0;
	std::vector<uint8>			votes;
	std::vector<uint32>			crc;
	std::vector<uint32>			v1;
	std::vector<uint32>			v2;
	std::map<int32, std::vector<Candidate> >	doubt;

	bool Valid() const
	{
		return sectors > 0 && (int32)votes.size() == sectors && (int32)crc.size() == sectors
			&& (int32)v1.size() == sectors && (int32)v2.size() == sectors;
	}
};


struct RecoverResult {
	int32	passes = 0;			// whole-track reads
	int32	rereads = 0;		// reads of single sectors
	int32	disputed = 0;		// sectors that reads gave different audio for
	int32	unread = 0;			// sectors no read returned
	int64	combinations = 0;	// what the last search tried
	int32	matches = 0;		// combinations that matched
	int32	decidedBy = 0;		// 1: this drive's own readings matched, 2: another drive's, 0: a vote
	int32	drives = 1;			// whose readings were put together
	int32	misaligned = 0;		// drives left out because their readings didn't line up
	int32	failedFrames = 0;	// frames the drive refused in the first pass
	double	errorSeconds = 0;	// how long those refusals took in all
	bool	matched = false;	// the audio matches what the database holds
	bool	noAnswer = false;	// the drive stopped answering
	std::vector<int32>	doubtFrames;	// sectors, from the start of the track, still in doubt
	SectorSigs	state;			// what is known of the track now, to keep for the next try
	BString	note;
};

// Reads a track again and again and settles what the reads disagree on. Sectors are
// compared as the track has them (the drive's offset applied), so the readings of several
// drives can be mixed: others holds what they read. A sector that every reading agrees on
// is taken as it is; for the others, every combination of the readings seen is tried against
// the checksums in targets (an AccurateRip track's submissions, version 1 or 2), and the one
// that matches is kept. With no match, each sector gets the reading seen most often. Writes
// the WAV file and passes the samples to receive(). progress() gets the share done and what
// is under way (0: whole-track reads, 1: sectors in doubt), how many are left or which pass
// it is, and which round. startFrame
// is absolute, as in the table of contents.
status_t RecoverTrack(const BString& device, int32 startFrame, int32 frameCount, int32 offset,
	int32 firstFrame, int32 endFrame, bool firstTrack, bool lastTrack,
	const std::set<uint32>& targets, const std::set<uint32>& crcTargets,
	const std::vector<AlignedPool>& others,
	int32 normalSpeed, const BString& target, const std::atomic<bool>& cancel,
	const std::function<void(float, int, int, int)>& progress,
	const std::function<void(const void*, size_t)>& receive, RecoverResult& result);


#endif
