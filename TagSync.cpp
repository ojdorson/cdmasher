#include "TagSync.h"

#include <Directory.h>
#include <Entry.h>
#include <Message.h>
#include <Node.h>
#include <Path.h>

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <taglib/fileref.h>
#include <taglib/id3v2tag.h>
#include <taglib/mpegfile.h>
#include <taglib/tpropertymap.h>


enum FieldKind {
	FIELD_TEXT,
	FIELD_YEAR,		// a number in the attribute; the tag may hold a fuller date
	FIELD_NUMBER	// like a track number, which a tag may write as "3/12"
};


static const struct {
	const char*	attribute;
	const char*	tag;
	const char*	label;
	FieldKind	kind;
} kFields[] = {
	{ "Media:Title", "TITLE", "title", FIELD_TEXT },
	{ "Audio:Artist", "ARTIST", "artist", FIELD_TEXT },
	{ "Audio:Album", "ALBUM", "album", FIELD_TEXT },
	{ "Audio:AlbumArtist", "ALBUMARTIST", "album artist", FIELD_TEXT },
	{ "Audio:Composer", "COMPOSER", "composer", FIELD_TEXT },
	{ "Media:Genre", "GENRE", "genre", FIELD_TEXT },
	{ "Audio:ISRC", "ISRC", "ISRC", FIELD_TEXT },
	{ "Audio:ReleaseDate", "RELEASEDATE", "release date", FIELD_TEXT },
	{ "Media:Year", "DATE", "year", FIELD_YEAR },
	{ "Audio:Track", "TRACKNUMBER", "track", FIELD_NUMBER },
	{ "Audio:Disc", "DISCNUMBER", "disc", FIELD_NUMBER }
};


bool
IsTaggedAudio(const char* name)
{
	BString file(name);
	for (const char* extension : { ".mp3", ".m4a", ".mp4", ".flac", ".ogg", ".oga", ".opus" }) {
		if (file.IEndsWith(extension))
			return true;
	}
	return false;
}


static TagLib::String
Text(const BString& value)
{
	return TagLib::String(value.String(), TagLib::String::UTF8);
}


static BString
Utf8(const TagLib::String& value)
{
	return BString(value.toCString(true));
}


TagSyncResult
SyncTags(const char* path, bool apply, BString& changed, BString& error)
{
	BNode node(path);
	if (node.InitCheck() != B_OK) {
		error = "couldn't read the file's attributes";
		return TAGS_FAILED;
	}
	TagLib::FileRef file(path, false);
	if (file.isNull() || file.file() == NULL || !file.file()->isValid()) {
		error = "couldn't read the tags";
		return TAGS_FAILED;
	}

	TagLib::PropertyMap properties = file.file()->properties();
	changed = "";
	for (const auto& field : kFields) {
		BString wanted;
		int32 number = 0;
		if (field.kind == FIELD_TEXT) {
			if (node.ReadAttrString(field.attribute, &wanted) != B_OK)
				continue;
			wanted.Trim();
		} else {
			if (node.ReadAttr(field.attribute, B_INT32_TYPE, 0, &number, sizeof(number))
					!= sizeof(number))
				continue;
			// track 0 is real, a disc or year of 0 isn't
			if (number < 0 || (number == 0 && strcmp(field.attribute, "Audio:Track") != 0))
				continue;
			wanted.SetToFormat("%d", (int)number);
		}
		if (wanted.IsEmpty())
			continue;

		TagLib::String key(field.tag);
		BString existing;
		if (properties.contains(key))
			existing = Utf8(properties[key].toString("; "));

		BString replacement(wanted);
		if (field.kind == FIELD_YEAR) {
			// "1989-08-23" already says 1989
			if (existing.StartsWith(wanted))
				continue;
		} else if (field.kind == FIELD_NUMBER) {
			if (atoi(existing.String()) == number && !existing.IsEmpty())
				continue;
			// keep the total of "3/12"
			int32 slash = existing.FindFirst('/');
			if (slash > 0)
				replacement << existing.String() + slash;
		} else if (existing == wanted)
			continue;

		if (!changed.IsEmpty())
			changed << ", ";
		changed << field.label;
		properties.replace(key, TagLib::StringList(Text(replacement)));
	}
	if (changed.IsEmpty())
		return TAGS_MATCH;
	if (!apply)
		return TAGS_DIFFER;

	file.file()->setProperties(properties);
	bool saved;
	TagLib::MPEG::File* mpeg = dynamic_cast<TagLib::MPEG::File*>(file.file());
	if (mpeg != NULL) {
		// keep the version the file has; CD Masher's MP3s are ID3v2.3
		TagLib::ID3v2::Tag* tag = mpeg->ID3v2Tag(false);
		TagLib::ID3v2::Version version = tag != NULL && tag->header() != NULL
			&& tag->header()->majorVersion() == 4 ? TagLib::ID3v2::v4 : TagLib::ID3v2::v3;
		saved = mpeg->save(TagLib::MPEG::File::ID3v2, TagLib::File::StripNone, version);
	} else
		saved = file.save();
	if (!saved) {
		error = "couldn't write the tags";
		return TAGS_FAILED;
	}
	return TAGS_UPDATED;
}


static void
Walk(const BEntry& entry, bool apply, const BMessenger& progress,
	const std::atomic<bool>& cancel, TagSyncReport& report)
{
	struct stat st;
	char name[B_FILE_NAME_LENGTH];
	if (cancel || entry.GetStat(&st) != B_OK || entry.GetName(name) != B_OK)
		return;
	// hidden folders hold unfinished work
	if (name[0] == '.')
		return;

	if (S_ISDIR(st.st_mode)) {
		BDirectory directory(&entry);
		BEntry child;
		while (!cancel && directory.GetNextEntry(&child, false) == B_OK)
			Walk(child, apply, progress, cancel, report);
		return;
	}
	if (!S_ISREG(st.st_mode) || !IsTaggedAudio(name))
		return;

	BPath path(&entry);
	BString changed, error;
	TagSyncResult result = SyncTags(path.Path(), apply, changed, error);
	report.files++;
	if (result == TAGS_MATCH)
		report.matched++;
	else if (result == TAGS_FAILED) {
		if (report.failed++ == 0)
			report.firstFailure << path.Path() << ": " << error;
	} else
		report.changed++;

	if (report.files % 10 == 0) {
		BMessage message(kMsgTagSyncProgress);
		message.AddInt32("files", report.files);
		message.AddInt32("changed", report.changed);
		// never wait on a busy window
		progress.SendMessage(&message, (BHandler*)NULL, 0);
	}
}


TagSyncReport
SyncTagsInFolders(const std::vector<BString>& folders, bool apply,
	const BMessenger& progress, const std::atomic<bool>& cancel)
{
	TagSyncReport report;
	for (const BString& folder : folders) {
		BEntry entry(folder.String(), true);
		if (entry.InitCheck() == B_OK)
			Walk(entry, apply, progress, cancel, report);
	}
	return report;
}


static void
FindWalk(const BEntry& entry, time_t since, time_t settled, bigtime_t deadline,
	const std::atomic<bool>& cancel, std::vector<BString>& paths, int32& scanned)
{
	struct stat st;
	char name[B_FILE_NAME_LENGTH];
	if (cancel || system_time() > deadline || entry.GetStat(&st) != B_OK
		|| entry.GetName(name) != B_OK || name[0] == '.')
		return;

	if (S_ISDIR(st.st_mode)) {
		BDirectory directory(&entry);
		BEntry child;
		while (!cancel && system_time() <= deadline
			&& directory.GetNextEntry(&child, false) == B_OK)
			FindWalk(child, since, settled, deadline, cancel, paths, scanned);
		return;
	}
	if (!S_ISREG(st.st_mode) || !IsTaggedAudio(name) || st.st_crtime > settled)
		return;
	scanned++;
	// a rip writes the attributes a moment after the file, so a few seconds are allowed
	if (st.st_ctime > since && st.st_ctime > st.st_mtime + 3) {
		BPath path(&entry);
		paths.push_back(BString(path.Path()));
	}
}


void
FindEditedAttributes(const char* folder, time_t since, time_t settled, bigtime_t deadline,
	const std::atomic<bool>& cancel, std::vector<BString>& paths, int32& scanned)
{
	BEntry entry(folder, true);
	if (entry.InitCheck() == B_OK)
		FindWalk(entry, since, settled, deadline, cancel, paths, scanned);
}
