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

#include <algorithm>
#include <set>

#include "CueSheet.h"
#include "Version.h"


bool
SamplesCRCTrimmed(const BString& wav, int64 skipStart, int64 skipEnd, uint32& crc)
{
	BFile file(wav.String(), B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size < 44)
		return false;
	int64 first = 44 + skipStart;
	int64 last = size - skipEnd;
	if (first > last || file.Seek(first, SEEK_SET) != first)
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
	int64 left = last - first;
	while (left > 0) {
		ssize_t bytes = file.Read(buffer.data(), (size_t)std::min<int64>(left, buffer.size()));
		if (bytes <= 0)
			return false;
		for (ssize_t i = 0; i < bytes; i++)
			crc = table[(crc ^ buffer[i]) & 0xff] ^ (crc >> 8);
		left -= bytes;
	}
	crc = ~crc;
	return true;
}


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


// SHA-256, for the signature line that ends a log
static BString
Sha256Hex(const BString& text)
{
	static const uint32 k[64] = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
		0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
		0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
		0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
		0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
		0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
		0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
		0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
		0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
		0xc67178f2 };
	uint32 h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c,
		0x1f83d9ab, 0x5be0cd19 };
	std::vector<uint8> data(text.String(), text.String() + text.Length());
	const uint64 bits = (uint64)data.size() * 8;
	data.push_back(0x80);
	while (data.size() % 64 != 56)
		data.push_back(0);
	for (int i = 7; i >= 0; i--)
		data.push_back((uint8)(bits >> (i * 8)));
	auto rotate = [](uint32 x, int n) { return (x >> n) | (x << (32 - n)); };
	for (size_t block = 0; block < data.size(); block += 64) {
		uint32 w[64];
		for (int i = 0; i < 16; i++) {
			const uint8* p = &data[block + i * 4];
			w[i] = ((uint32)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
		}
		for (int i = 16; i < 64; i++) {
			uint32 s0 = rotate(w[i - 15], 7) ^ rotate(w[i - 15], 18) ^ (w[i - 15] >> 3);
			uint32 s1 = rotate(w[i - 2], 17) ^ rotate(w[i - 2], 19) ^ (w[i - 2] >> 10);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}
		uint32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
		for (int i = 0; i < 64; i++) {
			uint32 s1 = rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25);
			uint32 ch = (e & f) ^ (~e & g);
			uint32 t1 = hh + s1 + ch + k[i] + w[i];
			uint32 s0 = rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22);
			uint32 maj = (a & b) ^ (a & c) ^ (b & c);
			uint32 t2 = s0 + maj;
			hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
		}
		h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g;
		h[7] += hh;
	}
	BString hex;
	for (int i = 0; i < 8; i++) {
		BString part;
		part.SetToFormat("%08" B_PRIx32, h[i]);
		hex << part;
	}
	return hex;
}


// Ends a log with a hash of everything above it, so a changed log can be noticed.
// Check it with sha256sum on the text before the last line.
static void
Sign(BString& text)
{
	if (!text.EndsWith("\n"))
		text << "\n";
	BString hash = Sha256Hex(text);
	text << "\n==== CD Masher log SHA-256: " << hash << " ====\n";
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
	if (job.readSpeed > 0)
		text << "Read speed:  set to " << (int)job.readSpeed << "x before reading, then put back\n";
	else
		text << "Read speed:  the drive's own default\n";
	for (const Output& output : job.outputs) {
		text << "Output:      " << FormatName(output.format);
		if (!output.quality.IsEmpty())
			text << " (" << output.quality << ")";
		text << "\n";
	}
	text << "AccurateRip: " << (job.checkAccurateRip ? "checked where possible" : "off") << "\n";
	text << "CTDB:        " << (job.checkCTDB ? "checked where possible" : "off") << "\n";

	// the table of contents, in the sectors and times the disc itself uses
	text << "\nTable of contents\n\n";
	text << "  Track     Start        Length      Start sector   End sector\n";
	for (const Track& track : job.album.tracks) {
		const int32 first = track.startFrame - 150;
		const int32 last = first + track.frames - 1;
		BString label("hid.");
		if (track.number != 0) {
			label = "";
			label << (int32)track.number;
		}
		BString line;
		line.SetToFormat("  %-5s %3d:%02d.%02d   %3d:%02d.%02d   %12d %12d\n",
			label.String(),
			(int)(first / 75 / 60), (int)(first / 75 % 60), (int)(first % 75),
			(int)(track.frames / 75 / 60), (int)(track.frames / 75 % 60),
			(int)(track.frames % 75), (int)first, (int)last);
		text << line;
	}
	if (canceled)
		text << "\nThe rip was stopped before it finished.\n";
	return text;
}


// the verdict, in the plain words people look for
static BString
Summary(const RipJob& job, const std::vector<TrackLog>& tracks, bool problems)
{
	int32 ripped = 0, verified = 0, mismatched = 0, uncertain = 0, failed = 0, ctdbVerified = 0;
	bool asked = false, ctdbAsked = false;
	for (const TrackLog& track : tracks) {
		if (track.files.empty())
			continue;
		ripped++;
		asked = asked || !track.accurate.IsEmpty();
		ctdbAsked = ctdbAsked || !track.ctdb.IsEmpty();
		if (track.ctdbConfidence >= 0)
			ctdbVerified++;
		if (track.arConfidence >= 0)
			verified++;
		if (track.arMismatch)
			mismatched++;
		if (track.method.StartsWith("careful, UNCERTAIN"))
			uncertain++;
		for (const LogFile& file : track.files) {
			if (file.attempted && file.result.StartsWith("FAILED")) {
				failed++;
				break;
			}
		}
	}
	BString text("\nSummary\n\n");
	BString line;
	line.SetToFormat("  Tracks ripped: %d, failed: %d\n", (int)ripped, (int)failed);
	text << line;
	if (!asked)
		text << "  AccurateRip: not checked, or the disc is not in its database\n";
	else {
		line.SetToFormat("  AccurateRip: %d of %d tracks verified, %d did not match\n",
			(int)verified, (int)ripped, (int)mismatched);
		text << line;
	}
	if (!ctdbAsked)
		text << "  CTDB: not checked, or the disc is not in its database\n";
	else {
		line.SetToFormat("  CTDB: %d of %d tracks verified\n", (int)ctdbVerified, (int)ripped);
		text << line;
	}
	if (job.careful) {
		line.SetToFormat(uncertain == 1
			? "  Careful reading: %d track could not be confirmed by a second read\n"
			: "  Careful reading: %d tracks could not be confirmed by a second read\n",
			(int)uncertain);
		text << line;
	} else
		text << "  Careful reading: not used (each track was read once)\n";
	text << (!problems && failed == 0 && mismatched == 0
		? "\n  No errors occurred\n" : "\n  There were errors or doubts: see the tracks above\n");
	text << "\nEnd of log\n";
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
	const std::vector<BString>& notes, time_t started, bool canceled, const BString& image,
	const BString& discNotes)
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
			// the second pass of careful reading is the "test"; it agrees or the track is flagged
			if (track.method.StartsWith("careful, and a second read agreed"))
				text << "  Copy CRC " << crc << ", test CRC " << crc << " (the two reads agree)\n";
			else if (track.method.StartsWith("careful, UNCERTAIN"))
				text << "  Copy CRC " << crc << ", the second read did NOT fully agree\n";
		}
		if (!track.accurate.IsEmpty())
			text << "  AccurateRip: " << track.accurate << "\n";
		if (!track.ctdb.IsEmpty())
			text << "  CTDB: " << track.ctdb << "\n";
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
			// a track that AccurateRip or CTDB vouched for lost time to pauses but not audio
			bool verified = track.accurate.StartsWith("matches") || track.ctdb.StartsWith("matches");
			BString note(notes[i]);
			if (verified) {
				note.ReplaceAll(" Worth a listen.", " The audio was verified, so this cost time, "
					"not quality.");
				text << "  Notes (the audio was verified):\n    ";
			} else {
				text << "  Notes:\n    ";
				problems = true;
			}
			text << note.Trim().ReplaceAll("\n", "\n    ") << "\n";
		}
		if (track.method.StartsWith("careful, UNCERTAIN") || track.arMismatch)
			problems = true;
	}
	if (!discNotes.IsEmpty())
		text << "\nDisc notes\n\n  " << BString(discNotes).Trim().ReplaceAll("\n", "\n  ") << "\n";
	if (!image.IsEmpty())
		text << "\nWhole-disc image\n\n  " << BString(image).Trim().ReplaceAll("\n", "\n  ")
			<< "\n";
	if (image.StartsWith("FAILED"))
		problems = true;
	text << Summary(job, tracks, problems);

	Sign(text);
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
			BString accurate("-");
			if (track.arConfidence >= 0)
				accurate.SetToFormat("AR ok (%d)", (int)track.arConfidence);
			else if (track.arMismatch)
				accurate = "AR MISMATCH";
			BString line;
			line.SetToFormat("%2d  %-8s  %-18s  %-12s  %s\n", (int)job.album.tracks[i].number,
				crc.IsEmpty() ? "-" : crc.String(), check.String(), accurate.String(),
				job.album.tracks[i].title.String());
			text << line;
		}
		bool trouble = false;
		for (const TrackLog& track : tracks) {
			for (const LogFile& file : track.files) {
				trouble = trouble || (file.attempted && !Saved(file));
			}
			trouble = trouble || track.method.StartsWith("careful, UNCERTAIN");
		}
		text << Summary(job, tracks, trouble);
		if (canceled)
			text << "The rip was stopped before it finished.\n";
		Sign(text);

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
	const std::vector<BString>& notes, time_t started, bool canceled, const BString& image,
	const BString& discNotes)
{
	bool complete = WriteDiagnosticLog(job, tracks, notes, started, canceled, image, discNotes);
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
