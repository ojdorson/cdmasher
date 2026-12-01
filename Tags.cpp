#include "Tags.h"

#include <File.h>

#include <string.h>

#include <vector>

#include <taglib/flacpicture.h>
#include <taglib/mp4file.h>
#include <taglib/opusfile.h>
#include <taglib/vorbisfile.h>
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


bool
WriteExtraTags(const BString& path, const Album& album, const Track& track, int32 trackTotal,
	Format format, const BString& cover)
{
	if (format == FORMAT_ALAC || format == FORMAT_AAC)
		return WriteMP4(path, album, track);
	if (format == FORMAT_VORBIS) {
		return WriteOgg<TagLib::Ogg::Vorbis::File>(path, album, track, trackTotal, cover);
	}
	if (format == FORMAT_OPUS)
		return WriteOgg<TagLib::Ogg::Opus::File>(path, album, track, trackTotal, cover);
	return true;
}
