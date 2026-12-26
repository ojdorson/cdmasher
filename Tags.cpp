#include "Tags.h"

#include <File.h>

#include <string.h>

#include <vector>

#include <taglib/fileref.h>
#include <taglib/flacpicture.h>
#include <taglib/id3v2tag.h>
#include <taglib/mpegfile.h>
#include <taglib/tpropertymap.h>
#include <taglib/mp4file.h>
#include <taglib/opusfile.h>
#include <taglib/vorbisfile.h>
#include <taglib/wavfile.h>
#include <taglib/attachedpictureframe.h>
#include <taglib/textidentificationframe.h>
#include <taglib/xiphcomment.h>


static TagLib::String
Text(const BString& value)
{
	return TagLib::String(value.String(), TagLib::String::UTF8);
}


static bool
WriteMP4(const BString& path, const Album& album, const Track& track)
{
	TagLib::MP4::File file(path.String(), false);
	if (!file.isValid() || file.tag() == NULL)
		return false;
	// the names MusicBrainz Picard uses; MP4 has no standard field for these
	auto set = [&](const char* name, const BString& value) {
		if (!value.IsEmpty()) {
			file.tag()->setItem(Text(BString("----:com.apple.iTunes:") << name),
				TagLib::MP4::Item(TagLib::StringList(Text(value))));
		}
	};
	set("ISRC", track.isrc);
	set("RELEASEDATE", album.releaseDate);
	set("ORIGINALDATE", album.year);
	set("MusicBrainz Album Id", album.releaseID);
	set("MusicBrainz Release Group Id", album.releaseGroupID);
	return file.save();
}


static bool
AddCover(TagLib::Ogg::XiphComment& comment, const BString& cover)
{
	BFile file(cover.String(), B_READ_ONLY);
	off_t size = 0;
	if (file.GetSize(&size) != B_OK || size < 4)
		return false;
	std::vector<char> data(size);
	if (file.Read(data.data(), size) != size)
		return false;

	TagLib::FLAC::Picture* picture = new TagLib::FLAC::Picture;
	picture->setType(TagLib::FLAC::Picture::FrontCover);
	picture->setMimeType(memcmp(data.data(), "\x89PNG", 4) == 0 ? "image/png" : "image/jpeg");
	picture->setData(TagLib::ByteVector(data.data(), data.size()));
	// the comment owns it from here
	comment.addPicture(picture);
	return true;
}


template<class File>
static bool
WriteOgg(const BString& path, const Album& album, const Track& track, int32 trackTotal,
	const BString& cover)
{
	File file(path.String(), false);
	if (!file.isValid() || file.tag() == NULL)
		return false;
	TagLib::Ogg::XiphComment& comment = *file.tag();
	auto set = [&](const char* name, const BString& value) {
		if (!value.IsEmpty())
			comment.addField(name, Text(value), true);
	};
	set("TITLE", track.title);
	set("ARTIST", track.artist);
	set("ALBUM", album.title);
	set("ALBUMARTIST", album.artist);
	set("COMPOSER", track.composer);
	set("ISRC", track.isrc);
	set("TRACKNUMBER", BString() << track.number);
	set("TRACKTOTAL", BString() << trackTotal);
	set("DISCNUMBER", BString() << album.disc);
	set("DISCTOTAL", BString() << album.discCount);
	set("DATE", album.year);
	set("ORIGINALDATE", album.year);
	set("RELEASEDATE", album.releaseDate);
	set("GENRE", album.genre);
	set("COMPILATION", album.compilation ? "1" : "");
	set("MUSICBRAINZ_ALBUMID", album.releaseID);
	set("MUSICBRAINZ_RELEASEGROUPID", album.releaseGroupID);
	if (!cover.IsEmpty() && !AddCover(comment, cover))
		return false;
	return file.save();
}


// A WAV file keeps its tags in an ID3v2 chunk, the way players that read tags from WAV expect.
static bool
WriteWAV(const BString& path, const Album& album, const Track& track, int32 trackTotal,
	const BString& cover)
{
	TagLib::RIFF::WAV::File file(path.String(), false);
	if (!file.isValid())
		return false;
	TagLib::PropertyMap properties;
	auto set = [&](const char* name, const BString& value) {
		if (!value.IsEmpty())
			properties.replace(name, TagLib::StringList(Text(value)));
	};
	set("TITLE", track.title);
	set("ARTIST", track.artist);
	set("ALBUM", album.title);
	set("ALBUMARTIST", album.artist);
	set("COMPOSER", track.composer);
	set("ISRC", track.isrc);
	set("TRACKNUMBER", BString() << track.number << "/" << trackTotal);
	set("DISCNUMBER", BString() << album.disc << "/" << album.discCount);
	set("DATE", album.year);
	set("GENRE", album.genre);
	set("COMPILATION", album.compilation ? "1" : "");
	set("MUSICBRAINZ_ALBUMID", album.releaseID);
	set("MUSICBRAINZ_RELEASEGROUPID", album.releaseGroupID);
	file.setProperties(properties);
	// ID3v2.3 has no frame for the release date, so it goes in a text frame of its own
	if (!album.releaseDate.IsEmpty() && file.ID3v2Tag() != NULL) {
		TagLib::ID3v2::UserTextIdentificationFrame* frame
			= new TagLib::ID3v2::UserTextIdentificationFrame("RELEASEDATE",
				TagLib::StringList(Text(album.releaseDate)), TagLib::String::UTF8);
		file.ID3v2Tag()->addFrame(frame);
	}
	if (!cover.IsEmpty() && file.ID3v2Tag() != NULL) {
		BFile image(cover.String(), B_READ_ONLY);
		off_t size = 0;
		if (image.GetSize(&size) != B_OK || size < 4)
			return false;
		std::vector<char> data(size);
		if (image.Read(data.data(), size) != size)
			return false;
		TagLib::ID3v2::AttachedPictureFrame* frame = new TagLib::ID3v2::AttachedPictureFrame;
		frame->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
		frame->setMimeType(memcmp(data.data(), "\x89PNG", 4) == 0 ? "image/png" : "image/jpeg");
		frame->setPicture(TagLib::ByteVector(data.data(), data.size()));
		file.ID3v2Tag()->addFrame(frame);
	}
	return file.save(TagLib::RIFF::WAV::File::ID3v2, TagLib::File::StripNone,
		TagLib::ID3v2::v3);
}


// The names MusicBrainz Picard uses, through TagLib's common field names so every format
// stores them its own way.
static bool
WriteIdentifiers(const BString& path, const Album& album, const Track& track,
	const TagFields& fields)
{
	TagLib::FileRef file(path.String(), false);
	if (file.isNull() || file.file() == NULL || !file.file()->isValid())
		return false;
	TagLib::PropertyMap properties = file.file()->properties();
	auto set = [&](const char* name, const BString& value) {
		if (!value.IsEmpty())
			properties.replace(name, TagLib::StringList(Text(value)));
	};
	set("MUSICBRAINZ_TRACKID", track.recordingID);
	set("MUSICBRAINZ_RELEASETRACKID", track.trackID);
	set("MUSICBRAINZ_ARTISTID", track.artistID);
	set("MUSICBRAINZ_ALBUMARTISTID", album.artistID);
	set("LABEL", album.label);
	set("CATALOGNUMBER", album.catalog);
	set("BARCODE", album.barcode);
	set("RELEASECOUNTRY", album.country);
	// the disc's layout, so a track can be checked against the databases later, and still
	// can after a copy to a file system that has no attributes
	for (const auto& field : fields)
		set(field.first.String(), field.second);
	file.file()->setProperties(properties);

	TagLib::MPEG::File* mpeg = dynamic_cast<TagLib::MPEG::File*>(file.file());
	if (mpeg == NULL)
		return file.save();
	TagLib::ID3v2::Tag* tag = mpeg->ID3v2Tag(false);
	bool v4 = tag != NULL && tag->header() != NULL && tag->header()->majorVersion() == 4;
	return mpeg->save(TagLib::MPEG::File::ID3v2, TagLib::File::StripNone,
		v4 ? TagLib::ID3v2::v4 : TagLib::ID3v2::v3, TagLib::File::DoNotDuplicate);
}


bool
WriteExtraTags(const BString& path, const Album& album, const Track& track, int32 trackTotal,
	Format format, const BString& cover, bool identifiers, const TagFields& fields)
{
	bool good = true;
	if (format == FORMAT_ALAC || format == FORMAT_AAC)
		good = WriteMP4(path, album, track);
	else if (format == FORMAT_WAV)
		good = WriteWAV(path, album, track, trackTotal, cover);
	else if (format == FORMAT_VORBIS)
		good = WriteOgg<TagLib::Ogg::Vorbis::File>(path, album, track, trackTotal, cover);
	else if (format == FORMAT_OPUS)
		good = WriteOgg<TagLib::Ogg::Opus::File>(path, album, track, trackTotal, cover);
	return good && (!identifiers || WriteIdentifiers(path, album, track, fields));
}


bool
CarryOverTags(const BString& oldPath, const BString& newPath)
{
	TagLib::FileRef old(oldPath.String(), false);
	TagLib::FileRef fresh(newPath.String(), false);
	if (old.isNull() || old.file() == NULL || !old.file()->isValid() || fresh.isNull()
			|| fresh.file() == NULL || !fresh.file()->isValid())
		return false;
	const TagLib::PropertyMap kept = old.file()->properties();
	TagLib::PropertyMap properties = fresh.file()->properties();
	for (TagLib::PropertyMap::ConstIterator it = kept.begin(); it != kept.end(); ++it) {
		// what describes the audio stays what the new file says
		if (it->first.startsWith("REPLAYGAIN_") || it->first.startsWith("R128_")
				|| it->first == "CDMASHER_TOC")
			continue;
		properties.replace(it->first, it->second);
	}
	fresh.file()->setProperties(properties);
	const TagLib::List<TagLib::VariantMap> pictures = old.file()->complexProperties("PICTURE");
	if (!pictures.isEmpty())
		fresh.file()->setComplexProperties("PICTURE", pictures);
	TagLib::MPEG::File* mpeg = dynamic_cast<TagLib::MPEG::File*>(fresh.file());
	if (mpeg == NULL)
		return fresh.save();
	TagLib::ID3v2::Tag* tag = mpeg->ID3v2Tag(false);
	bool v4 = tag != NULL && tag->header() != NULL && tag->header()->majorVersion() == 4;
	return mpeg->save(TagLib::MPEG::File::ID3v2, TagLib::File::StripNone,
		v4 ? TagLib::ID3v2::v4 : TagLib::ID3v2::v3, TagLib::File::DoNotDuplicate);
}


bool
AddTagFields(const BString& path, const TagFields& fields)
{
	TagLib::FileRef file(path.String(), false);
	if (file.isNull() || file.file() == NULL || !file.file()->isValid())
		return false;
	TagLib::PropertyMap properties = file.file()->properties();
	for (const auto& field : fields) {
		if (!field.second.IsEmpty())
			properties.replace(field.first.String(), TagLib::StringList(Text(field.second)));
	}
	file.file()->setProperties(properties);
	TagLib::MPEG::File* mpeg = dynamic_cast<TagLib::MPEG::File*>(file.file());
	if (mpeg == NULL)
		return file.save();
	TagLib::ID3v2::Tag* tag = mpeg->ID3v2Tag(false);
	bool v4 = tag != NULL && tag->header() != NULL && tag->header()->majorVersion() == 4;
	return mpeg->save(TagLib::MPEG::File::ID3v2, TagLib::File::StripNone,
		v4 ? TagLib::ID3v2::v4 : TagLib::ID3v2::v3, TagLib::File::DoNotDuplicate);
}
