#include "RipLog.h"

#include <Entry.h>
#include <File.h>
#include <NodeInfo.h>

#include <stdio.h>
#include <time.h>

#include <set>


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


static BString
Header(const RipJob& job, time_t started, bool canceled)
{
	char when[64];
	strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S %Z", localtime(&started));

	BString text("CD Masher rip log\n\n");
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


bool
WriteRipLogs(const RipJob& job, const std::vector<TrackLog>& tracks,
	const std::vector<BString>& notes, time_t started, bool canceled)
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
		BString text = Header(job, started, canceled);
		for (size_t i = 0; i < tracks.size(); i++) {
			const TrackLog& track = tracks[i];
			BString files;
			for (const LogFile& file : track.files) {
				if (FolderOf(file.path) != folder)
					continue;
				files << "  " << FormatName(file.format) << ": " << file.result << "\n";
				files << "    " << file.path.String() + folder.Length() + 1 << "\n";
			}
			if (files.IsEmpty())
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
			text << files;
			if (!notes[i].IsEmpty())
				text << "  Notes:\n    " << BString(notes[i]).Trim().ReplaceAll("\n", "\n    ")
					<< "\n";
		}
		text << "\nNot compared with AccurateRip or any other database.\n";

		char date[16];
		strftime(date, sizeof(date), "%Y%m%d", localtime(&started));
		// later logs of the same day are numbered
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
