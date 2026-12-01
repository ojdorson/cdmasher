#include "Settings.h"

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
	"alac quality", "aac quality", "vorbis quality", "opus quality" };


Settings::Settings()
{
	formats[FORMAT_MP3].enabled = true;
}


void
Settings::Load()
{
	BPath path;
	if (SettingsPath(path) != B_OK)
		return;
	BFile file(path.Path(), B_READ_ONLY);
	BMessage message;
	if (file.InitCheck() != B_OK || message.Unflatten(&file) != B_OK)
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
	for (int i = FORMAT_AAC; i < FORMAT_COUNT; i++) {
		if (!message.HasString("folder", i)) {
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
	message.FindMessage("columns", &columns);
	message.FindStrings("skipped drives", &skippedDrives);
	setupShown = message.GetBool("setup shown", false);
	message.FindMessage("layout", &layout);
	message.FindString("layout source", &layoutSource);
	applyLayout = message.GetBool("apply layout", true);
	ejectWhenDone = message.GetBool("eject when done", true);
	directRead = message.GetBool("direct read", true);
	carefulRead = message.GetBool("careful read", false);
	ripWhenInserted = message.GetBool("rip when inserted", false);
	warmUp = message.GetBool("warm up", false);
	preferredSource = message.GetInt32("preferred source", 0);
	useGnudb = message.GetBool("use gnudb", false);
	gnudbEmail = message.GetString("gnudb email", "");
	message.FindMessage("drive offsets", &driveOffsets);
	message.FindMessage("offset sources", &offsetSources);
	message.FindMessage("drive direct read", &driveDirectRead);
	message.FindMessage("drive warm up", &driveWarmUp);
	message.FindMessage("releases", &fReleases);
}


bool
Settings::DirectReadFor(const BString& drive) const
{
	return drive.IsEmpty() ? directRead : driveDirectRead.GetBool(drive.String(), directRead);
}


bool
Settings::WarmUpFor(const BString& drive) const
{
	return drive.IsEmpty() ? warmUp : driveWarmUp.GetBool(drive.String(), warmUp);
}


void
Settings::SetDirectRead(const BString& drive, bool on)
{
	if (drive.IsEmpty()) {
		directRead = on;
		return;
	}
	driveDirectRead.RemoveName(drive.String());
	driveDirectRead.AddBool(drive.String(), on);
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
	message.AddMessage("columns", &columns);
	message.AddStrings("skipped drives", skippedDrives);
	message.AddBool("setup shown", setupShown);
	message.AddMessage("layout", &layout);
	message.AddString("layout source", layoutSource);
	message.AddBool("apply layout", applyLayout);
	message.AddBool("eject when done", ejectWhenDone);
	message.AddBool("direct read", directRead);
	message.AddBool("careful read", carefulRead);
	message.AddBool("rip when inserted", ripWhenInserted);
	message.AddBool("warm up", warmUp);
	message.AddInt32("preferred source", preferredSource);
	message.AddBool("use gnudb", useGnudb);
	message.AddString("gnudb email", gnudbEmail);
	message.AddMessage("drive offsets", &driveOffsets);
	message.AddMessage("offset sources", &offsetSources);
	message.AddMessage("drive direct read", &driveDirectRead);
	message.AddMessage("drive warm up", &driveWarmUp);
	message.AddMessage("releases", &fReleases);

	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK)
		message.Flatten(&file);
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
