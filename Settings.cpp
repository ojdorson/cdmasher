#include "Settings.h"

#include <algorithm>
#include <string>

#include "Suite.h"

#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Volume.h>


static status_t
SettingsPath(BPath& path)
{
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	if (status == B_OK)
		status = path.Append("CDMasher_settings");
	return status;
}


BString
VolumeName(const BString& folder)
{
	entry_ref ref;
	char name[B_FILE_NAME_LENGTH] = "";
	if (BEntry(folder.String()).GetRef(&ref) == B_OK)
		BVolume(ref.device).GetName(name);
	return name;
}


// the lossless entries are unused but keep the list in step with the formats
static const char* kQualityKeys[FORMAT_COUNT] = { "mp3 quality", "flac quality",
	"alac quality", "aac quality", "vorbis quality", "opus quality", "image quality" };


Settings::Settings()
{
	formats[FORMAT_MP3].enabled = true;
}


void
Settings::Load()
{
	_LoadFile();
	_AdoptSuite();
}


void
Settings::_LoadFile()
{
	BPath path;
	if (SettingsPath(path) != B_OK)
		return;
	// the file, or failing that the copy kept before its last replacement: a crash
	// can leave the newest file empty or unreadable
	BMessage message;
	bool loaded = false;
	for (int attempt = 0; attempt < 2 && !loaded; attempt++) {
		BString name(path.Path());
		if (attempt == 1)
			name << ".bak";
		BFile file(name.String(), B_READ_ONLY);
		message.MakeEmpty();
		loaded = file.InitCheck() == B_OK && message.Unflatten(&file) == B_OK;
	}
	if (!loaded)
		return;

	for (int i = 0; i < FORMAT_COUNT; i++) {
		message.FindBool("enabled", i, &formats[i].enabled);
		message.FindString("folder", i, &formats[i].folder);
		message.FindString("volume", i, &formats[i].volume);
	}
	for (int i = 0; i < FORMAT_COUNT; i++)
		quality[i] = message.GetInt32(kQualityKeys[i], 0);
	int32 lossy = message.GetInt32("lossy format", FORMAT_MP3);
	if (lossy >= 0 && lossy < FORMAT_COUNT && IsLossy((Format)lossy))
		lossyFormat = (Format)lossy;
	// settings from when both could be on keep FLAC if it was
	int32 lossless = message.GetInt32("lossless format",
		!formats[FORMAT_FLAC].enabled && formats[FORMAT_ALAC].enabled
			? FORMAT_ALAC : FORMAT_FLAC);
	if (lossless == FORMAT_FLAC || lossless == FORMAT_ALAC)
		losslessFormat = (Format)lossless;
	// formats added since the file was saved start in the MP3 folder
	// (an image has no folder until it is chosen)
	for (int i = FORMAT_AAC; i < FORMAT_COUNT; i++) {
		if (i != FORMAT_IMAGE && !message.HasString("folder", i)) {
			formats[i].folder = formats[FORMAT_MP3].folder;
			formats[i].volume = formats[FORMAT_MP3].volume;
		}
	}
	message.FindBool("id3v1", &id3v1);
	message.FindRect("frame", &frame);
	// Find*() overwrites the default when the field is missing
	mp3CoverEdge = message.GetInt32("mp3 cover size", 600);
	losslessCoverEdge = message.GetInt32("lossless cover size", 1200);
	message.FindBool("save cover", &saveCover);
	coverName = message.GetString("cover name", "cover");
	coverQuality = message.GetInt32("cover quality", 95);
	coverMaxKB = message.GetInt32("cover max kb", 0);
	useCAA = message.GetBool("use caa", true);
	useITunes = message.GetBool("use itunes", true);
	useDeezer = message.GetBool("use deezer", true);
	useDiscogs = message.GetBool("use discogs", true);
	useGenreList = message.GetBool("use genre list", true);
	useFolderCover = message.GetBool("use folder cover", true);
	useDiscogsInfo = message.GetBool("use discogs info", true);
	checkUpdates = message.GetBool("check updates", true);
	lastUpdateCheck = message.GetInt64("last update check", 0);
	notifiedUpdate = message.GetString("notified update", "");
	discogsToken = message.GetString("discogs token", "");
	preferredCover = message.GetInt32("preferred cover", 0);
	message.FindMessage("columns", &columns);
	message.FindStrings("skipped drives", &skippedDrives);
	setupShown = message.GetBool("setup shown", false);
	message.FindMessage("layout", &layout);
	message.FindString("layout source", &layoutSource);
	applyLayout = message.GetBool("apply layout", true);
	ejectWhenDone = message.GetBool("eject when done", true);
	carefulRead = message.GetBool("careful read", false);
	mergeDisc = message.GetString("merge disc", "");
	mergeOrigin = message.GetString("merge origin", "");
	mergeDrives = message.GetInt32("merge drives", 0);
	mergeTracks.clear();
	int32 mergeTrack;
	for (int32 i = 0; message.FindInt32("merge track", i, &mergeTrack) == B_OK; i++)
		mergeTracks.push_back(mergeTrack);
	ripWhenInserted = message.GetBool("rip when inserted", false);
	warmUp = message.GetBool("warm up", false);
	cueSheet = message.GetBool("cue sheet", false);
	names.album = message.GetString("album pattern", names.album.String());
	names.compilation = message.GetString("compilation pattern", names.compilation.String());
	albumLog = message.GetBool("album log", false);
	extraTags = message.GetBool("extra tags", true);
	replayGain = message.GetBool("replay gain", true);
	bothNames = message.GetBool("both names", true);
	checkAccurateRip = message.GetBool("accuraterip", true);
	checkCTDB = message.GetBool("ctdb", true);
	repairCTDB = message.GetBool("ctdb repair", true);
	recheckUnverified = message.GetBool("recheck unverified", true);
	preferredSource = message.GetInt32("preferred source", 0);
	useMusicBrainz = message.GetBool("use musicbrainz", true);
	useCDText = message.GetBool("use cdtext", true);
	useHaiku = message.GetBool("use haiku", true);
	useGnudb = message.GetBool("use gnudb", false);
	gnudbEmail = message.GetString("gnudb email", "");
	message.FindMessage("drive offsets", &driveOffsets);
	message.FindMessage("offset sources", &offsetSources);
	message.FindMessage("drive warm up", &driveWarmUp);
	message.FindMessage("drive names", &driveNames);
	message.FindMessage("monitor colors", &monitorColors);
	message.FindMessage("drive eject", &driveEject);
	message.FindMessage("drive speed", &driveSpeed);
	message.FindMessage("drive calibration", &driveCalibration);
	message.FindMessage("drive no close", &driveNoClose);
	message.FindMessage("releases", &fReleases);
}


bool
Settings::WarmUpFor(const BString& drive) const
{
	return drive.IsEmpty() ? warmUp : driveWarmUp.GetBool(drive.String(), warmUp);
}


void
Settings::SetWarmUp(const BString& drive, bool on)
{
	if (drive.IsEmpty()) {
		warmUp = on;
		return;
	}
	driveWarmUp.RemoveName(drive.String());
	driveWarmUp.AddBool(drive.String(), on);
}


int32
Settings::SpeedFor(const BString& drive) const
{
	return drive.IsEmpty() ? 0 : driveSpeed.GetInt32(drive.String(), 0);
}


void
Settings::SetSpeed(const BString& drive, int32 speed)
{
	if (drive.IsEmpty())
		return;
	driveSpeed.RemoveName(drive.String());
	if (speed > 0)
		driveSpeed.AddInt32(drive.String(), speed);
}


bool
Settings::EjectFor(const BString& drive) const
{
	return drive.IsEmpty() ? ejectWhenDone : driveEject.GetBool(drive.String(), ejectWhenDone);
}


void
Settings::SetEject(const BString& drive, bool on)
{
	if (drive.IsEmpty())
		return;
	driveEject.RemoveName(drive.String());
	driveEject.AddBool(drive.String(), on);
}


bool
Settings::CanCloseTray(const BString& drive) const
{
	return !driveNoClose.GetBool(drive.String(), false);
}


void
Settings::SetCanCloseTray(const BString& drive, bool can)
{
	driveNoClose.RemoveName(drive.String());
	if (!can)
		driveNoClose.AddBool(drive.String(), true);
}


static std::string
Lowered(std::string text)
{
	std::transform(text.begin(), text.end(), text.begin(), ::tolower);
	return text;
}


static std::string
WithoutSlash(std::string path)
{
	while (path.size() > 1 && path.back() == '/')
		path.pop_back();
	return path;
}


void
Settings::_AdoptSuite()
{
	// the token another app was given is the token
	std::string token = DiscogsToken();
	if (!token.empty())
		discogsToken = token.c_str();

	// a first start in a library other apps already know: use their folders, a lossless one
	// for the lossless formats and a lossy one for the others
	bool any = false;
	for (const FormatSettings& format : formats)
		any = any || !format.folder.IsEmpty();
	std::vector<std::string> roots = LibraryRoots();
	if (any || roots.empty())
		return;
	auto choose = [&](bool lossless) {
		const char* words[2][3] = { { "lossy", "mp3", "aac" }, { "lossless", "flac", "alac" } };
		for (const std::string& root : roots) {
			std::string name = Lowered(root);
			for (const char* word : words[lossless ? 1 : 0]) {
				if (name.find(word) != std::string::npos)
					return root;
			}
		}
		return roots.front();
	};
	for (int i = 0; i < FORMAT_COUNT; i++) {
		if (i == FORMAT_IMAGE)
			continue;
		std::string root = choose(!IsLossy((Format)i));
		formats[i].folder = root.c_str();
		formats[i].volume = VolumeName(formats[i].folder);
	}
}


void
Settings::_ShareWithSuite() const
{
	std::string token = discogsToken.String();
	if (token != DiscogsToken())
		SaveDiscogsToken(token);

	std::vector<std::string> roots = LibraryRoots();
	bool added = false;
	for (const FormatSettings& format : formats) {
		if (!format.enabled || format.folder.IsEmpty())
			continue;
		std::string folder = WithoutSlash(format.folder.String());
		bool known = false;
		for (const std::string& root : roots)
			known = known || WithoutSlash(root) == folder;
		if (!known) {
			roots.push_back(folder);
			added = true;
		}
	}
	if (added)
		SaveLibraryRoots(roots);
}


void
Settings::Save() const
{
	BPath path;
	if (SettingsPath(path) != B_OK)
		return;
	BMessage message;
	for (const FormatSettings& format : formats) {
		message.AddBool("enabled", format.enabled);
		message.AddString("folder", format.folder);
		message.AddString("volume", format.volume);
	}
	for (int i = 0; i < FORMAT_COUNT; i++)
		message.AddInt32(kQualityKeys[i], quality[i]);
	message.AddInt32("lossy format", lossyFormat);
	message.AddInt32("lossless format", losslessFormat);
	message.AddBool("id3v1", id3v1);
	message.AddRect("frame", frame);
	message.AddInt32("mp3 cover size", mp3CoverEdge);
	message.AddInt32("lossless cover size", losslessCoverEdge);
	message.AddBool("save cover", saveCover);
	message.AddString("cover name", coverName);
	message.AddInt32("cover quality", coverQuality);
	message.AddInt32("cover max kb", coverMaxKB);
	message.AddBool("use caa", useCAA);
	message.AddBool("use itunes", useITunes);
	message.AddBool("use deezer", useDeezer);
	message.AddBool("use discogs", useDiscogs);
	message.AddBool("use genre list", useGenreList);
	message.AddBool("use folder cover", useFolderCover);
	message.AddBool("use discogs info", useDiscogsInfo);
	message.AddBool("check updates", checkUpdates);
	message.AddInt64("last update check", lastUpdateCheck);
	message.AddString("notified update", notifiedUpdate);
	message.AddString("discogs token", discogsToken);
	message.AddInt32("preferred cover", preferredCover);
	message.AddMessage("columns", &columns);
	message.AddStrings("skipped drives", skippedDrives);
	message.AddBool("setup shown", setupShown);
	message.AddMessage("layout", &layout);
	message.AddString("layout source", layoutSource);
	message.AddBool("apply layout", applyLayout);
	message.AddBool("eject when done", ejectWhenDone);
	message.AddBool("careful read", carefulRead);
	if (!mergeDisc.IsEmpty()) {
		message.AddString("merge disc", mergeDisc);
		message.AddString("merge origin", mergeOrigin);
		message.AddInt32("merge drives", mergeDrives);
		for (int32 track : mergeTracks)
			message.AddInt32("merge track", track);
	}
	message.AddBool("rip when inserted", ripWhenInserted);
	message.AddBool("warm up", warmUp);
	message.AddBool("cue sheet", cueSheet);
	message.AddString("album pattern", names.album);
	message.AddString("compilation pattern", names.compilation);
	message.AddBool("album log", albumLog);
	message.AddBool("extra tags", extraTags);
	message.AddBool("replay gain", replayGain);
	message.AddBool("both names", bothNames);
	message.AddBool("accuraterip", checkAccurateRip);
	message.AddBool("ctdb", checkCTDB);
	message.AddBool("ctdb repair", repairCTDB);
	message.AddBool("recheck unverified", recheckUnverified);
	message.AddInt32("preferred source", preferredSource);
	message.AddBool("use musicbrainz", useMusicBrainz);
	message.AddBool("use cdtext", useCDText);
	message.AddBool("use haiku", useHaiku);
	message.AddBool("use gnudb", useGnudb);
	message.AddString("gnudb email", gnudbEmail);
	message.AddMessage("drive offsets", &driveOffsets);
	message.AddMessage("offset sources", &offsetSources);
	message.AddMessage("drive warm up", &driveWarmUp);
	message.AddMessage("drive names", &driveNames);
	message.AddMessage("monitor colors", &monitorColors);
	message.AddMessage("drive eject", &driveEject);
	message.AddMessage("drive speed", &driveSpeed);
	message.AddMessage("drive calibration", &driveCalibration);
	message.AddMessage("drive no close", &driveNoClose);
	message.AddMessage("releases", &fReleases);

	// moved into place when complete: a crash while saving must not cost every setting
	BString temporary(path.Path());
	temporary << ".new";
	BFile file(temporary.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK)
		return;
	status_t status = message.Flatten(&file);
	// on disk before it replaces the old file, or a crash can leave the new name on empty data
	if (status == B_OK)
		status = file.Sync();
	file.Unset();
	if (status == B_OK) {
		// the last good file stays as the fallback Load() uses
		BString backup(path.Path());
		backup << ".bak";
		BEntry current(path.Path());
		if (current.Exists())
			current.Rename(backup.String(), true);
		status = BEntry(temporary.String()).Rename(path.Path(), true);
	}
	if (status != B_OK)
		BEntry(temporary.String()).Remove();
	else
		_ShareWithSuite();
}


BString
Settings::ChosenRelease(const BString& discID) const
{
	BString release;
	fReleases.FindString(discID.String(), &release);
	return release;
}


void
Settings::SetChosenRelease(const BString& discID, const BString& releaseID)
{
	fReleases.RemoveName(discID.String());
	fReleases.AddString(discID.String(), releaseID);
}
