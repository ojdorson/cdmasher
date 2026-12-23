#include "SavedDisc.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>

#include "Process.h"


static bool
RecordPath(const BString& discID, BString& path, bool create)
{
	if (discID.IsEmpty())
		return false;
	BPath folder;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &folder) != B_OK
			|| folder.Append("CDMasher/discs") != B_OK)
		return false;
	if (create && create_directory(folder.Path(), 0755) != B_OK)
		return false;
	BString name(discID);
	name.ReplaceAll("/", "_");
	path = folder.Path();
	path << "/" << name;
	return true;
}


static void
PutTrack(BMessage& album, const Track& track)
{
	BMessage message;
	message.AddInt32("number", track.number);
	message.AddString("title", track.title);
	message.AddString("artist", track.artist);
	message.AddString("composer", track.composer);
	message.AddString("isrc", track.isrc);
	message.AddString("recording", track.recordingID);
	message.AddString("track id", track.trackID);
	message.AddString("artist id", track.artistID);
	message.AddInt64("length", track.length);
	album.AddMessage("track", &message);
}


static void
PutAlbum(BMessage& message, const Album& album)
{
	message.AddString("artist", album.artist);
	message.AddString("title", album.title);
	message.AddString("year", album.year);
	message.AddString("release date", album.releaseDate);
	message.AddString("genre", album.genre);
	message.AddString("country", album.country);
	message.AddString("label", album.label);
	message.AddString("catalog", album.catalog);
	message.AddString("barcode", album.barcode);
	message.AddString("release id", album.releaseID);
	message.AddString("group id", album.releaseGroupID);
	message.AddString("artist id", album.artistID);
	message.AddInt32("disc", album.disc);
	message.AddInt32("disc count", album.discCount);
	message.AddBool("compilation", album.compilation);
	message.AddBool("has cover", album.hasCover);
	message.AddBool("exact disc", album.exactDisc);
	message.AddBool("official", album.official);
	message.AddBool("barcode match", album.barcodeMatch);
	for (const Track& track : album.tracks)
		PutTrack(message, track);
}


static void
GetAlbum(const BMessage& message, Album& album)
{
	album.artist = message.GetString("artist", "");
	album.title = message.GetString("title", "");
	album.year = message.GetString("year", "");
	album.releaseDate = message.GetString("release date", "");
	album.genre = message.GetString("genre", "");
	album.country = message.GetString("country", "");
	album.label = message.GetString("label", "");
	album.catalog = message.GetString("catalog", "");
	album.barcode = message.GetString("barcode", "");
	album.releaseID = message.GetString("release id", "");
	album.releaseGroupID = message.GetString("group id", "");
	album.artistID = message.GetString("artist id", "");
	album.disc = message.GetInt32("disc", 1);
	album.discCount = message.GetInt32("disc count", 1);
	album.compilation = message.GetBool("compilation", false);
	album.hasCover = message.GetBool("has cover", false);
	album.exactDisc = message.GetBool("exact disc", false);
	album.official = message.GetBool("official", false);
	album.barcodeMatch = message.GetBool("barcode match", false);
	album.tracks.clear();
	BMessage entry;
	for (int32 i = 0; message.FindMessage("track", i, &entry) == B_OK; i++) {
		Track track;
		track.number = entry.GetInt32("number", i + 1);
		track.title = entry.GetString("title", "");
		track.artist = entry.GetString("artist", "");
		track.composer = entry.GetString("composer", "");
		track.isrc = entry.GetString("isrc", "");
		track.recordingID = entry.GetString("recording", "");
		track.trackID = entry.GetString("track id", "");
		track.artistID = entry.GetString("artist id", "");
		track.length = entry.GetInt64("length", 0);
		album.tracks.push_back(track);
	}
}


bool
LoadSavedDisc(const BString& discID, SavedDisc& saved)
{
	saved = SavedDisc();
	BString path;
	if (!RecordPath(discID, path, false))
		return false;
	BFile file(path.String(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK)
		return false;
	BMessage album;
	if (message.FindMessage("album", &album) != B_OK)
		return false;
	GetAlbum(album, saved.album);
	if (saved.album.tracks.empty())
		return false;
	saved.edited = message.GetBool("edited", false);
	saved.source = message.GetInt32("source", 0);
	saved.cover = message.GetString("cover", "");
	BString item;
	for (int32 i = 0; message.FindString("offered", i, &item) == B_OK; i++)
		saved.offered.push_back(item);
	saved.valid = true;
	return true;
}


void
StoreSavedDisc(const BString& discID, const SavedDisc& saved)
{
	BString path;
	if (!RecordPath(discID, path, true))
		return;
	BMessage message;
	message.AddBool("edited", saved.edited);
	message.AddInt32("source", saved.source);
	message.AddString("cover", saved.cover);
	for (const BString& item : saved.offered)
		message.AddString("offered", item);
	BMessage album;
	PutAlbum(album, saved.album);
	message.AddMessage("album", &album);

	BString temporary(path);
	temporary << ".new";
	BFile file(temporary.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK)
		return;
	status_t status = message.Flatten(&file);
	if (status == B_OK)
		status = file.Sync();
	file.Unset();
	if (status != B_OK || BEntry(temporary.String()).Rename(path.String(), true) != B_OK)
		BEntry(temporary.String()).Remove();
}


void
ForgetSavedDisc(const BString& discID)
{
	BString path;
	if (RecordPath(discID, path, false))
		BEntry(path.String()).Remove();
}
