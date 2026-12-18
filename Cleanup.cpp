#include "Cleanup.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Volume.h>

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include <algorithm>
#include <set>

#include "DriveLog.h"
#include "Record.h"


static const time_t kDay = 24 * 60 * 60;
static const time_t kAnswersKept = 2 * kDay;
static const time_t kCoversKept = 30 * kDay;
static const int64 kCoverBytes = 200LL * 1024 * 1024;
static const time_t kRetryKept = 30 * kDay;
static const time_t kYear = 365 * kDay;
// a job that began a moment ago may be using its files
static const time_t kJustNow = 10 * 60;


// The entries of a folder, taken all at once so that removing them can't disturb the walk. As
// references: every BEntry holds a file descriptor open, and a folder of hundreds of them
// would use up the program's.
static std::vector<entry_ref>
EntriesOf(BDirectory& directory)
{
	std::vector<entry_ref> entries;
	entry_ref ref;
	while (directory.GetNextRef(&ref) == B_OK)
		entries.push_back(ref);
	return entries;
}


static int64
Remove(BEntry& entry)
{
	struct stat st;
	if (entry.GetStat(&st) != B_OK)
		return 0;
	if (S_ISDIR(st.st_mode)) {
		BDirectory directory(&entry);
		int64 freed = 0;
		for (const entry_ref& ref : EntriesOf(directory)) {
			BEntry inner(&ref);
			freed += Remove(inner);
		}
		entry.Remove();
		return freed;
	}
	const int64 size = st.st_size;
	return entry.Remove() == B_OK ? size : 0;
}


int64
RemoveOlderThan(const BString& folder, time_t seconds, time_t now)
{
	BDirectory directory(folder.String());
	if (directory.InitCheck() != B_OK)
		return 0;
	int64 freed = 0;
	for (const entry_ref& ref : EntriesOf(directory)) {
		BEntry entry(&ref);
		struct stat st;
		if (entry.GetStat(&st) != B_OK)
			continue;
		BPath path(&entry);
		if (S_ISDIR(st.st_mode)) {
			freed += RemoveOlderThan(BString(path.Path()), seconds, now);
			BDirectory inside(&entry);
			BEntry first;
			if (inside.GetNextEntry(&first) != B_OK && now - st.st_mtime > seconds)
				entry.Remove();
		} else if (now - st.st_mtime > seconds) {
			const int64 size = st.st_size;
			if (entry.Remove() == B_OK)
				freed += size;
		}
	}
	return freed;
}


int64
LimitFolderBytes(const BString& folder, int64 most)
{
	struct Item {
		BString		path;
		time_t		changed;
		int64		size;
	};
	std::vector<Item> items;
	int64 total = 0;
	BDirectory directory(folder.String());
	for (const entry_ref& ref : EntriesOf(directory)) {
		BEntry entry(&ref);
		struct stat st;
		if (entry.GetStat(&st) != B_OK || S_ISDIR(st.st_mode))
			continue;
		BPath path(&entry);
		items.push_back({ BString(path.Path()), st.st_mtime, (int64)st.st_size });
		total += st.st_size;
	}
	std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
		return a.changed < b.changed;
	});
	int64 freed = 0;
	for (const Item& item : items) {
		if (total <= most)
			break;
		BEntry file(item.path.String());
		if (file.Remove() == B_OK) {
			total -= item.size;
			freed += item.size;
		}
	}
	return freed;
}


int64
RemoveStale(const BString& folder, time_t quiet, time_t now)
{
	BDirectory directory(folder.String());
	if (directory.InitCheck() != B_OK)
		return 0;
	int64 freed = 0;
	for (const entry_ref& ref : EntriesOf(directory)) {
		BEntry entry(&ref);
		struct stat st;
		if (entry.GetStat(&st) == B_OK && now - st.st_mtime > quiet)
			freed += Remove(entry);
	}
	BEntry first;
	BDirectory again(folder.String());
	if (again.GetNextEntry(&first) != B_OK)
		BEntry(folder.String()).Remove();
	return freed;
}


BString
TrimDriveLog(const BString& log, time_t oldest)
{
	BString kept;
	int32 start = 0;
	while (start < log.Length()) {
		int32 end = log.FindFirst('\n', start);
		if (end < 0)
			end = log.Length();
		BString line;
		log.CopyInto(line, start, end - start);
		start = end + 1;
		struct tm when = {};
		if (sscanf(line.String(), "%d-%d-%dT%d:%d:%d", &when.tm_year, &when.tm_mon,
				&when.tm_mday, &when.tm_hour, &when.tm_min, &when.tm_sec) == 6) {
			when.tm_year -= 1900;
			when.tm_mon -= 1;
			when.tm_isdst = -1;
			if (mktime(&when) < oldest)
				continue;
		}
		kept << line << "\n";
	}
	return kept;
}


static BString
CachePath(const char* name)
{
	BPath path;
	find_directory(B_USER_CACHE_DIRECTORY, &path);
	path.Append("CDMasher");
	path.Append(name);
	return BString(path.Path());
}


void
CleanUpStorage(const std::vector<BString>& outputFolders)
{
	const time_t now = time(NULL);
	int64 work = 0, answers = 0, covers = 0, retry = 0, merge = 0, log = 0;

	// read files and the hidden work folders: whatever a job left is of a job that is over
	work += RemoveStale(CachePath("work"), kJustNow, now);
	std::set<BString> roots;
	for (const BString& output : outputFolders) {
		BEntry entry(output.String(), true);
		BVolume volume;
		BDirectory top;
		BPath topPath;
		if (entry.GetVolume(&volume) == B_OK && volume.GetRootDirectory(&top) == B_OK
				&& topPath.SetTo(&top, NULL) == B_OK)
			roots.insert(BString(topPath.Path()) << "/.cdmasher-work");
		// older versions made it inside the output folder
		roots.insert(BString(output) << "/.cdmasher-work");
	}
	for (const BString& root : roots)
		work += RemoveStale(root, kJustNow, now);

	answers += RemoveOlderThan(CachePath("answers"), kAnswersKept, now);
	covers += RemoveOlderThan(CachePath("covers"), kCoversKept, now);
	covers += LimitFolderBytes(CachePath("covers"), kCoverBytes);
	retry += RemoveOlderThan(CachePath("retry"), kRetryKept, now);

	// the pools older versions kept for Recover: gone when no record of their disc is left
	{
		std::set<BString> withRecords;
		BDirectory records(RecordFolder().String());
		for (const entry_ref& ref : EntriesOf(records))
			withRecords.insert(BString(ref.name));
		BDirectory pools(CachePath("merge").String());
		for (const entry_ref& ref : EntriesOf(pools)) {
			BEntry entry(&ref);
			const char* name = ref.name;
			struct stat st;
			if (entry.GetStat(&st) != B_OK)
				continue;
			if (withRecords.count(BString(name)) == 0 || now - st.st_mtime > kYear)
				merge += Remove(entry);
		}
	}

	// the drive log, a year back
	BPath logPath;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &logPath) == B_OK) {
		logPath.Append("CDMasher/drive-log.txt");
		BFile file(logPath.Path(), B_READ_ONLY);
		off_t size = 0;
		if (file.InitCheck() == B_OK && file.GetSize(&size) == B_OK && size > 0) {
			BString text;
			char* buffer = text.LockBuffer(size);
			const ssize_t got = file.Read(buffer, size);
			text.UnlockBuffer(got > 0 ? got : 0);
			file.Unset();
			const BString kept = TrimDriveLog(text, now - kYear);
			if (kept.Length() < text.Length()) {
				BString temporary(logPath.Path());
				temporary << ".new";
				BFile out(temporary.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
				if (out.InitCheck() == B_OK
						&& out.Write(kept.String(), kept.Length()) == kept.Length()) {
					out.Unset();
					BEntry(temporary.String()).Rename(logPath.Path(), true);
					log = text.Length() - kept.Length();
				} else
					BEntry(temporary.String()).Remove();
			}
		}
	}

	const int64 total = work + answers + covers + retry + merge + log;
	if (total > 0) {
		auto megabytes = [](int64 bytes) {
			BString text;
			text.SetToFormat("%.1f MB", bytes / 1048576.0);
			return text;
		};
		LogDriveEvent("cleanup", { { "work files", megabytes(work) }, { "answers", megabytes(answers) },
			{ "covers", megabytes(covers) }, { "retry", megabytes(retry) },
			{ "old pools", megabytes(merge) }, { "log", megabytes(log) } });
	}
}
