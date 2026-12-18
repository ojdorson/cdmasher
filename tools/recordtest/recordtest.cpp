// Saves and loads records of unverified tracks, including ones written before the audibility
// note was kept. It writes under a disc ID of its own in the real records folder and removes
// it again. Build and run with run.sh, after make, on Haiku.

#include "Record.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Path.h>

#include <stdio.h>
#include <string.h>

static int sFailed = 0;
static const char* kDisc = "RECORDTEST-REMOVE-ME";


static void
Expect(bool ok, const char* what)
{
	printf("%s  %s\n", ok ? "pass" : "FAIL", what);
	if (!ok)
		sFailed++;
}


static TrackRecord
Sample(int32 track)
{
	TrackRecord record;
	record.discID = kDisc;
	record.album = "Album";
	record.title = "Title";
	record.trackNumber = track;
	record.firstTrack = 1;
	record.toc = { 1000, 150, 5000 };
	record.drives.push_back("Drive A");
	record.copy = 2;
	return record;
}


// the record's file with its last bytes cut off, as an older version wrote it
static void
Truncate(int32 track, off_t cut)
{
	BString path = RecordFolder();
	path << "/" << kDisc << "/t" << track << ".rec";
	BFile file(path.String(), B_READ_WRITE);
	off_t size = 0;
	file.GetSize(&size);
	file.SetSize(size - cut);
}


int
main()
{
	RemoveDiscRecords(kDisc);

	// a stub: it says only that the track didn't verify
	TrackRecord stub = Sample(1);
	stub.audibility = "a click at 0:37";
	Expect(SaveRecord(stub), "a stub record saves");
	TrackRecord loaded;
	Expect(LoadRecord(kDisc, 1, loaded), "and loads");
	Expect(loaded.audibility == "a click at 0:37", "the audibility note comes back");
	Expect(loaded.title == "Title" && loaded.copy == 2 && loaded.drives.size() == 1
		&& loaded.toc.size() == 3, "so does the rest of it");

	// a record with sectors and one doubtful reading
	TrackRecord full = Sample(2);
	full.state.sectors = 3;
	full.state.votes = { 2, 2, 1 };
	full.state.crc = { 1, 2, 3 };
	full.state.v1 = { 4, 5, 6 };
	full.state.v2 = { 7, 8, 9 };
	Candidate candidate;
	candidate.count = 2;
	candidate.data.assign(2352, 0x5a);
	full.state.doubt[2].push_back(candidate);
	full.audibility = "faint tick";
	Expect(SaveRecord(full), "a record with sectors saves");
	TrackRecord back;
	Expect(LoadRecord(kDisc, 2, back), "and loads");
	Expect(back.state.sectors == 3 && back.state.doubt.size() == 1
		&& back.state.doubt[2][0].count == 2 && back.state.doubt[2][0].data[100] == 0x5a,
		"its sectors and the doubtful reading come back");
	Expect(back.audibility == "faint tick", "and the note after them");

	// written before the note existed: nothing after the doubtful readings
	Truncate(1, 4 + 15);
	TrackRecord old;
	Expect(LoadRecord(kDisc, 1, old), "an older stub record still loads");
	Expect(old.audibility.IsEmpty() && old.title == "Title", "with no note");
	Truncate(2, 4 + 10);
	Expect(LoadRecord(kDisc, 2, old), "an older full record still loads");
	Expect(old.audibility.IsEmpty() && old.state.sectors == 3, "with no note");

	// saving over a record replaces it whole and leaves nothing beside it
	TrackRecord again = Sample(2);
	again.title = "Second title";
	again.audibility = "";
	Expect(SaveRecord(again), "a record saves over an older one");
	TrackRecord replaced;
	Expect(LoadRecord(kDisc, 2, replaced) && replaced.title == "Second title"
		&& replaced.state.sectors == 0, "and it is the new one, whole");
	{
		BDirectory folder(RecordFolder().String());
		BEntry entry;
		int stray = 0;
		while (folder.GetNextEntry(&entry) == B_OK) {
			char name[B_FILE_NAME_LENGTH];
			entry.GetName(name);
			if (strstr(name, ".tmp") != NULL)
				stray++;
		}
		Expect(stray == 0, "no temporary file is left in the records folder");
	}

	RemoveDiscRecords(kDisc);
	Expect(!LoadRecord(kDisc, 1, old), "removed");

	printf("%s\n", sFailed == 0 ? "all passed" : "SOME FAILED");
	return sFailed == 0 ? 0 : 1;
}
