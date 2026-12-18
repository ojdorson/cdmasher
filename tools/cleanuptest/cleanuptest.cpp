// Tries the storage cleanup on a made-up folder, never the real ones.
// Build and run with run.sh, on Haiku.

#include "../../Cleanup.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utime.h>

static int sFailed = 0;
static const time_t kDay = 24 * 60 * 60;


static void
Expect(bool ok, const char* what)
{
	printf("%s  %s\n", ok ? "pass" : "FAIL", what);
	if (!ok)
		sFailed++;
}


static void
Make(const BString& path, size_t size, time_t when)
{
	BFile file(path.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	BString filler;
	char* buffer = filler.LockBuffer(size);
	memset(buffer, 'x', size);
	filler.UnlockBuffer(size);
	file.Write(filler.String(), size);
	file.Unset();
	struct utimbuf times = { when, when };
	utime(path.String(), &times);
}


static bool
Exists(const BString& path)
{
	return BEntry(path.String()).Exists();
}


int
main()
{
	char pattern[] = "/tmp/cleanuptest-XXXXXX";
	const BString root(mkdtemp(pattern));
	const time_t now = time(NULL);

	// by age
	BString answers = BString(root) << "/answers";
	create_directory(answers.String(), 0755);
	Make(BString(answers) << "/old", 100, now - 3 * kDay);
	Make(BString(answers) << "/new", 100, now - 3600);
	const int64 freed = RemoveOlderThan(answers, 2 * kDay, now);
	Expect(freed == 100 && !Exists(BString(answers) << "/old") && Exists(BString(answers) << "/new"),
		"old files go, recent ones stay, and the bytes are counted");

	// by size: the oldest go first
	BString covers = BString(root) << "/covers";
	create_directory(covers.String(), 0755);
	Make(BString(covers) << "/a", 1000, now - 5 * kDay);
	Make(BString(covers) << "/b", 1000, now - 3 * kDay);
	Make(BString(covers) << "/c", 1000, now - 1 * kDay);
	const int64 cut = LimitFolderBytes(covers, 2500);
	Expect(cut == 1000 && !Exists(BString(covers) << "/a") && Exists(BString(covers) << "/b")
		&& Exists(BString(covers) << "/c"), "over the limit, the oldest file goes first");
	Expect(LimitFolderBytes(covers, 2500) == 0, "under the limit, nothing goes");

	// a folder of many files: listing it must not use up the program's file descriptors
	BString many = BString(root) << "/many";
	create_directory(many.String(), 0755);
	for (int i = 0; i < 900; i++)
		Make(BString(many) << "/f" << i, 10, now - 40 * kDay);
	Expect(RemoveOlderThan(many, 30 * kDay, now) == 9000, "nine hundred old files all go");
	for (int i = 0; i < 900; i++)
		Make(BString(many) << "/g" << i, 1000, now - i * 60);
	Expect(LimitFolderBytes(many, 500000) == 400000, "and the size limit sees them all");

	// stale work: folders and what is in them, unless a job has just touched them
	BString work = BString(root) << "/work";
	create_directory((BString(work) << "/_dev_old").String(), 0755);
	Make(BString(work) << "/_dev_old/track.wav", 500, now - 3600);
	create_directory((BString(work) << "/_dev_busy").String(), 0755);
	Make(BString(work) << "/_dev_busy/track.wav", 500, now - 10);
	{
		struct utimbuf old = { now - 3600, now - 3600 }, fresh = { now - 10, now - 10 };
		utime((BString(work) << "/_dev_old").String(), &old);
		utime((BString(work) << "/_dev_busy").String(), &fresh);
	}
	const int64 stale = RemoveStale(work, 10 * 60, now);
	Expect(stale == 500 && !Exists(BString(work) << "/_dev_old")
		&& Exists(BString(work) << "/_dev_busy/track.wav"),
		"a stale work folder goes whole; one a job just used stays");
	Expect(RemoveStale(BString(root) << "/missing", 60, now) == 0, "a missing folder is fine");

	// the drive log
	const BString log(
		"2024-01-05T10:00:00\trip\tdrive=A\n"
		"2026-12-01T10:00:00\trip\tdrive=B\n"
		"not a dated line\n");
	struct tm yearAgo = {};
	yearAgo.tm_year = 2025 - 1900;
	yearAgo.tm_mon = 11;
	yearAgo.tm_mday = 18;
	yearAgo.tm_isdst = -1;
	const BString trimmed = TrimDriveLog(log, mktime(&yearAgo));
	Expect(trimmed.FindFirst("2024-01-05") < 0 && trimmed.FindFirst("2026-12-01") >= 0
		&& trimmed.FindFirst("not a dated line") >= 0,
		"the drive log loses lines older than a year and keeps the rest");

	BEntry(root.String()).Remove();
	system((BString("rm -rf ") << root).String());
	printf("%s\n", sFailed == 0 ? "all passed" : "SOME FAILED");
	return sFailed == 0 ? 0 : 1;
}
