#include "CueSheet.h"

#include <Entry.h>
#include <File.h>
#include <NodeInfo.h>

#include <stdio.h>

#include <map>


static BString
Quoted(const BString& text)
{
	BString quoted(text);
	quoted.ReplaceAll("\"", "'");
	quoted.ReplaceAll("\r", " ");
	quoted.ReplaceAll("\n", " ");
	return BString("\"") << quoted << "\"";
}


static BString
FolderOf(const BString& path)
{
	BString folder(path);
	folder.Truncate(folder.FindLast('/'));
	return folder;
}


// the ISRC is twelve letters and digits, without the dashes people write
static BString
CleanISRC(const BString& isrc)
{
	BString clean(isrc);
	clean.RemoveAll("-");
	clean.RemoveAll(" ");
	return clean.Length() == 12 ? clean : BString();
}


struct Saved {
	int32	index;
	BString	name;
};


bool
WriteCueSheets(const RipJob& job, const std::vector<TrackLog>& tracks)
{
	// the files each format saved, by folder, in track order
	std::map<std::pair<BString, int32>, std::vector<Saved>> sheets;
	std::map<BString, int32> formatsInFolder;
	for (size_t i = 0; i < tracks.size(); i++) {
		for (const LogFile& file : tracks[i].files) {
			if (!file.attempted || file.result != "saved and checked")
				continue;
			BString folder = FolderOf(file.path);
			std::vector<Saved>& list = sheets[{ folder, file.format }];
			if (list.empty())
				formatsInFolder[folder]++;
			list.push_back({ (int32)i, BString(file.path.String() + folder.Length() + 1) });
		}
	}

	bool complete = true;
	for (const auto& sheet : sheets) {
		const BString& folder = sheet.first.first;
		const Format format = (Format)sheet.first.second;
		const Album& album = job.album;

		BString text;
		if (!album.genre.IsEmpty())
			text << "REM GENRE " << Quoted(album.genre) << "\n";
		if (!album.year.IsEmpty())
			text << "REM DATE " << album.year << "\n";
		text << "REM COMMENT " << Quoted("CD Masher") << "\n";
		text << "PERFORMER " << Quoted(album.artist) << "\n";
		text << "TITLE " << Quoted(album.title) << "\n";
		for (const Saved& saved : sheet.second) {
			const Track& track = album.tracks[saved.index];
			if (track.number < 1) {
				text << "REM HIDDEN TRACK " << Quoted(saved.name) << "\n";
				continue;
			}
			// MP3 has its own file type; the rest are described as audio files
			text << "FILE " << Quoted(saved.name) << (format == FORMAT_MP3 ? " MP3" : " WAVE")
				<< "\n";
			BString number;
			number.SetToFormat("%02d", (int)track.number);
			text << "  TRACK " << number << " AUDIO\n";
			text << "    TITLE " << Quoted(track.title) << "\n";
			text << "    PERFORMER "
				<< Quoted(track.artist.IsEmpty() ? album.artist : track.artist) << "\n";
			BString isrc = CleanISRC(track.isrc);
			if (!isrc.IsEmpty())
				text << "    ISRC " << isrc << "\n";
			text << "    INDEX 01 00:00:00\n";
		}

		// one sheet per disc, and per format when formats share a folder
		BString path(folder);
		path << "/" << SafeName(album.title, false);
		if (album.discCount > 1)
			path << " (disc " << album.disc << ")";
		if (formatsInFolder[folder] > 1)
			path << " (" << FormatName(format) << ")";
		path << ".cue";
		BFile file(path.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
		if (file.InitCheck() != B_OK
			|| file.Write(text.String(), text.Length()) != text.Length()) {
			complete = false;
			continue;
		}
		BNodeInfo(&file).SetType("text/plain");
	}
	return complete;
}
