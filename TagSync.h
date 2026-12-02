#ifndef TAG_SYNC_H
#define TAG_SYNC_H


#include <Messenger.h>
#include <String.h>

#include <atomic>
#include <vector>


// Copies what the Haiku attributes say into the tags inside an audio file, for the
// formats CD Masher writes: MP3, MP4 (Apple Lossless and AAC), FLAC, Ogg Vorbis and
// Opus. A tag is only changed where there's an attribute that differs from it, and
// nothing is removed; covers and other tags are left as they are.
enum TagSyncResult {
	TAGS_MATCH,		// nothing to change
	TAGS_DIFFER,	// something would change, and apply was false
	TAGS_UPDATED,
	TAGS_FAILED
};

// Whether the file's name says it's a format that has tags to update.
bool IsTaggedAudio(const char* name);

// changed lists the tags that differ, in words. error says why a file failed.
TagSyncResult SyncTags(const char* path, bool apply, BString& changed, BString& error);


struct TagSyncReport {
	int32	files = 0;		// audio files looked at
	int32	matched = 0;
	int32	changed = 0;	// differ, or were updated
	int32	failed = 0;
	BString	firstFailure;	// path and reason of the first
};


// Files below a folder whose attributes were edited since a time: their status changed
// after that, and noticeably later than their contents did. Tag editors change both
// together, so a file they saved isn't one of these. Only file information is read, no
// audio file is opened. Files created after "settled" are left out, so a rip that's
// still being finished is never picked up. Stops at the deadline (a system_time()) or
// when cancelled.
void FindEditedAttributes(const char* folder, time_t since, time_t settled,
	bigtime_t deadline, const std::atomic<bool>& cancel, std::vector<BString>& paths, int32& scanned);

// Goes through folders and the folders in them, one file at a time. Cancelling takes
// effect between files.
const uint32 kMsgTagSyncProgress = 'tsPr';		// "files" and "changed" int32
TagSyncReport SyncTagsInFolders(const std::vector<BString>& folders, bool apply,
	const BMessenger& progress, const std::atomic<bool>& cancel);


#endif
