#ifndef RECORD_H
#define RECORD_H


#include <String.h>
#include <SupportDefs.h>

#include <time.h>
#include <utility>
#include <vector>

#include "Recover.h"


// What CD Masher keeps about a track that never verified, so a later try, on another drive or
// another day, can go on from here. About a megabyte: the copy itself is the saved file, so
// only a signature of each sector and the audio of the sectors still in doubt are stored.
struct TrackRecord {
	BString						discID;			// the disc, by Rip:DiscID
	BString						album;			// for the banner
	BString						title;
	int32						trackNumber = 0;
	int32						firstTrack = 1;
	std::vector<uint32>			toc;			// as the rip had it, lead-out first
	bool						firstOnDisc = false;
	bool						lastOnDisc = false;
	int32						copy = 1;		// 1 for the first disc, 2 for another copy
	time_t						created = 0;
	time_t						updated = 0;
	time_t						checked = 0;
	std::vector<BString>		drives;			// the drives that have read it
	BString						audibility;		// what Recover made of the spots still in doubt
	std::vector<std::pair<BString, BString> >	files;	// format name, path, of the saved copy
	SectorSigs					state;
};

BString RecordFolder();
// the table of contents without its empty slots: the lead-out, then each track's start
std::vector<uint32> TrimToc(const std::vector<uint32>& offsets, int32 firstTrack);
// and back, with the empty slots a Disc has
std::vector<uint32> FullOffsets(const TrackRecord& record);
uint32 CddbIdOf(const std::vector<uint32>& offsets, int32 firstTrack, int32 lastTrack);
// every record, newest first
std::vector<TrackRecord> AllRecords();
int64 RecordBytes(const TrackRecord& record);
void RemoveDiscRecords(const BString& discID);
bool SaveRecord(const TrackRecord& record);
bool LoadRecord(const BString& discID, int32 trackNumber, TrackRecord& record);
void RemoveRecord(const BString& discID, int32 trackNumber);

// The record as a pool of readings for Recover, given the audio of the copy it describes (the
// whole track as the track has it) to stand for every sector that isn't in doubt.
bool PoolFromRecord(const TrackRecord& record, const std::vector<uint8>& audio,
	AlignedPool& pool);


#endif
