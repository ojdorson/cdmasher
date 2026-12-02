#include "RipLog.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <NodeInfo.h>
#include <Path.h>

#include <stdio.h>
#include <sys/stat.h>
#include <time.h>

#include <set>

#include "CueSheet.h"
#include "Version.h"


bool
SamplesCRC(const BString& wav, uint32& crc)
{
	BFile file(wav.String(), B_READ_ONLY);
	if (file.InitCheck() != B_OK || file.Seek(44, SEEK_SET) != 44)
		return false;
	uint32 table[256];
	for (uint32 i = 0; i < 256; i++) {
		uint32 value = i;
		for (int bit = 0; bit < 8; bit++)
			value = value & 1 ? 0xedb88320 ^ (value >> 1) : value >> 1;
		table[i] = value;
	}
	crc = 0xffffffff;
	std::vector<uint8> buffer(256 * 1024);
	ssize_t bytes;
	while ((bytes = file.Read(buffer.data(), buffer.size())) > 0) {
		for (ssize_t i = 0; i < bytes; i++)
			crc = table[(crc ^ buffer[i]) & 0xff] ^ (crc >> 8);
	}
	crc = ~crc;
	return bytes == 0;
}


static BString
FolderOf(const BString& path)
{
	BString folder(path);
	folder.Truncate(folder.FindLast('/'));
	return folder;
}


BString
RipLogFolder()
{
	BPath path;
	find_directory(B_USER_CACHE_DIRECTORY, &path);
	path.Append("CDMasher/logs");
	return BString(path.Path());
}


static BString
Header(const RipJob& job, time_t started, bool canceled)
{
	char when[64];
	strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S %Z", localtime(&started));

	BString text("CD Masher rip log, ");
	text << CDMASHER_VERSION << "\n\n";
	text << "Date:        " << when << "\n";
	text << "Album:       " << job.album.artist << " - " << job.album.title;
	if (job.album.discCount > 1)
		text << " (disc " << job.album.disc << " of " << job.album.discCount << ")";
	text << "\n";
	text << "Disc ID:     " << job.discID << "\n";
	if (!job.album.releaseID.IsEmpty())
		text << "Release ID:  " << job.album.releaseID << "\n";
	text << "Drive:       " << (job.driveName.IsEmpty() ? "unknown" : job.driveName.String())
		<< "\n";
	text << "Reading:     " << (job.careful ? "careful"
		: job.directRead ? "direct" : "Haiku's CD file system") << "\n";
	if (job.careful || job.directRead) {
		BString offset;
		offset.SetToFormat("%+d samples", (int)job.readOffset);
		text << "Read offset: " << offset;
		if (!job.offsetSource.IsEmpty())
			text << ", " << job.offsetSource;
		text << "\n";
	}
	text << "Warm-up:     " << (job.warmUp ? "on" : "off") << "\n";
	for (const Output& output : job.outputs) {
		text << "Output:      " << FormatName(output.format);
		if (!output.quality.IsEmpty())
			text << " (" << output.quality << ")";
		text << "\n";
	}
	if (canceled)
		text << "\nThe rip was stopped before it finished.\n";
	return text;
}


static bool
Saved(const LogFile& file)
{
	return file.attempted && file.result == "saved and checked";
}


// the whole story of a rip, kept in the cache and cleared after a while
static bool
WriteDiagnosticLog(const RipJob& job, const std::vector<TrackLog>& tracks,
	const std::vector<BString>& notes, time_t started, bool canceled)
{
	BString text = Header(job, started, canceled);
	bool problems = false;
	for (size_t i = 0; i < tracks.size(); i++) {
		const TrackLog& track = tracks[i];
		if (track.files.empty())
			continue;
		text << "\nTrack " << job.album.tracks[i].number << ": "
			<< job.album.tracks[i].title << "\n";
		if (!track.method.IsEmpty())
			text << "  Read: " << track.method << "\n";
		if (track.hasCRC) {
			BString crc;
			crc.SetToFormat("%08" B_PRIX32, track.crc);
			text << "  CRC-32 of the audio read: " << crc << "\n";
		}
		if (track.readTime > 0) {
			BString since("first read of the rip");
			if (track.gap >= 0)
				since.SetToFormat("%.1f s since the last read ended", track.gap);
			BString timing;
			double seconds = job.album.tracks[i].length / 1e6;
			timing.SetToFormat("  Timing: waited %.1f s for an encoder, %s, read in %.1f s "
				"(%.1fx)\n", track.waited, since.String(), track.readTime,
				seconds / track.readTime);
			text << timing;
		}
		for (const LogFile& file : track.files) {
			text << "  " << FormatName(file.format) << ": " << file.result << "\n";
			text << "    " << file.path << "\n";
			if (file.result.StartsWith("FAILED"))
				problems = true;
		}
		if (!notes[i].IsEmpty()) {
			text << "  Notes:\n    " << BString(notes[i]).Trim().ReplaceAll("\n", "\n    ")
				<< "\n";
			problems = true;
		}
	}
	text << "\nNot compared with AccurateRip or any other database.\n";

	BString folder = RipLogFolder();
	if (create_directory(folder.String(), 0755) != B_OK)
		return false;
	char when[32];
	strftime(when, sizeof(when), "%Y%m%d-%H%M%S", localtime(&started));
	BString name(when);
	name << " " << SafeName(BString(job.album.artist) << " - " << job.album.title, false);
	if (job.album.discCount > 1)
		name << " (disc " << job.album.disc << ")";
	if (problems)
		name << " (problems)";
	BString path(folder);
	path << "/" << name << ".txt";
	BFile file(path.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK || file.Write(text.String(), text.Length()) != text.Length())
		return false;
	BNodeInfo(&file).SetType("text/plain");
	return true;
}


// what an audiophile expects to find with a rip, and no more
static bool
WriteAlbumLogs(const RipJob& job, const std::vector<TrackLog>& tracks, time_t started,
	bool canceled)
{
	std::set<BString> folders;
	for (const TrackLog& track : tracks) {
		for (const LogFile& file : track.files) {
			if (file.attempted && BEntry(FolderOf(file.path).String()).IsDirectory())
				folders.insert(FolderOf(file.path));
		}
	}

	bool complete = true;
	for (const BString& folder : folders) {
		char when[64];
		strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S %Z", localtime(&started));
		BString text("CD Masher rip log, ");
		text << CDMASHER_VERSION << "\n" << when << "\n\n";
		text << job.album.artist << " - " << job.album.title;
		if (job.album.discCount > 1)
			text << " (disc " << job.album.disc << " of " << job.album.discCount << ")";
		text << "\n";
		text << "Drive:   " << (job.driveName.IsEmpty() ? "unknown" : job.driveName.String())
			<< "\n";
		text << "Reading: " << (job.careful ? "careful"
			: job.directRead ? "direct" : "Haiku's CD file system") << "\n";
		if (job.careful || job.directRead) {
			BString offset;
			offset.SetToFormat("%+d samples", (int)job.readOffset);
			text << "Offset:  " << offset;
			if (!job.offsetSource.IsEmpty())
				text << ", " << job.offsetSource;
			text << "\n";
		}
		text << "\n";
		for (size_t i = 0; i < tracks.size(); i++) {
			const TrackLog& track = tracks[i];
			bool here = false, failed = false;
			for (const LogFile& file : track.files) {
				if (FolderOf(file.path) != folder || !file.attempted)
					continue;
				here = true;
				failed = failed || !Saved(file);
			}
			if (!here)
				continue;
			BString check = failed ? "FAILED"
				: track.method.StartsWith("careful, UNCERTAIN") ? "UNCERTAIN"
				: track.method.StartsWith("careful") ? "second read agreed" : "single read";
			BString crc;
			if (track.hasCRC)
				crc.SetToFormat("%08" B_PRIX32, track.crc);
			BString line;
			line.SetToFormat("%2d  %-8s  %-18s  %s\n", (int)job.album.tracks[i].number,
				crc.IsEmpty() ? "-" : crc.String(), check.String(),
				job.album.tracks[i].title.String());
			text << line;
		}
		text << "\nNot compared with AccurateRip or any other database.\n";
		if (canceled)
			text << "The rip was stopped before it finished.\n";

		char date[16];
		strftime(date, sizeof(date), "%Y%m%d", localtime(&started));
		// later logs of the same day are numbered, and none is replaced
		BFile file;
		status_t status = B_FILE_EXISTS;
		for (int number = 1; status == B_FILE_EXISTS && number < 1000; number++) {
			BString path(folder);
			path << "/CD Masher log " << date;
			if (number > 1)
				path << " (" << number << ")";
			path << ".txt";
			status = file.SetTo(path.String(),
				B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
		}
		if (status != B_OK
			|| file.Write(text.String(), text.Length()) != text.Length()) {
			complete = false;
			continue;
		}
		BNodeInfo(&file).SetType("text/plain");
	}
	return complete;
}


bool
WriteRipLogs(const RipJob& job, const std::vector<TrackLog>& tracks,
	const std::vector<BString>& notes, time_t started, bool canceled)
{
	bool complete = WriteDiagnosticLog(job, tracks, notes, started, canceled);
	if (job.albumLog && !WriteAlbumLogs(job, tracks, started, canceled))
		complete = false;
	if (job.cueSheet && !WriteCueSheets(job, tracks))
		complete = false;
	return complete;
}


// Only CD Masher's own cache folder is ever cleared. A log that mentions trouble
// is kept much longer, since it's the one worth looking at later.
void
PruneRipLogs()
{
	const time_t now = time(NULL);
	BDirectory directory(RipLogFolder().String());
	BEntry entry;
	while (directory.GetNextEntry(&entry) == B_OK) {
		char name[B_FILE_NAME_LENGTH];
		struct stat st;
		if (entry.GetName(name) != B_OK || entry.GetStat(&st) != B_OK || !S_ISREG(st.st_mode))
			continue;
		BString file(name);
		const time_t keep = file.EndsWith(" (problems).txt") ? 365 * 86400 : 30 * 86400;
		if (now - st.st_mtime > keep)
			entry.Remove();
	}
}
