#include "Ripper.h"

#include "AccurateRip.h"

#include "CarefulReader.h"
#include "Recover.h"
#include "Glitch.h"
#include "Loudness.h"
#include "Record.h"
#include "DriveCalibration.h"
#include "CTDB.h"
#include "CTDBRepair.h"
#include "CueSheet.h"
#include "DriveInfo.h"
#include "DriveLog.h"
#include "RipLog.h"
#include "Tags.h"

#include <ctype.h>
#include <Autolock.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Locker.h>
#include <Message.h>
#include <fs_attr.h>
#include <Node.h>
#include <NodeInfo.h>
#include <OS.h>
#include <Path.h>
#include <TranslationUtils.h>
#include <Volume.h>
#include <fs_info.h>

#include <algorithm>
#include <mutex>
#include <map>
#include <memory>
#include <set>
#include <stdlib.h>
#include <string.h>

#include "Layout.h"
#include "Process.h"
#include "Reader.h"
#include "Version.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Ripper"


static const int64 kBytesPerSecond = 44100 * 4;
// read speed is only measured over spans this long, so a burst from a cache
// doesn't set the record
static const bigtime_t kSpeedSpan = 2000000;
static const bigtime_t kLiveSpan = 1000000;
// cdda-fs presents each track as a WAV with a plain 44 byte header
static const off_t kWaveHeader = 44;
// FNV-1a: the hash only has to show whether two sets of samples match
static const uint64 kHashStart = 0xcbf29ce484222325ULL;
// a FLAC picture block can't exceed 16 MB
static const off_t kMaxCoverSize = 15 * 1024 * 1024;
static const int kLargestEdge = 3000;
// Ogg Vorbis and Opus store a picture as base64 text in the comment header, which some
// players read in 16 MB at most (Android's parser): 16 MB / 4 * 3, less the header
static const off_t kMaxOggCoverSize = 11 * 1024 * 1024;


const char*
Extension(Format format)
{
	static const char* kExtensions[] = { "mp3", "flac", "m4a", "m4a", "ogg", "opus", "flac" };
	return kExtensions[format];
}


const char*
FormatName(Format format)
{
	static const char* kNames[] = { "MP3", "FLAC", "ALAC", "AAC", "Ogg Vorbis", "Opus", "FLAC image" };
	return format >= 0 && format < FORMAT_COUNT ? kNames[format] : "";
}


bool
IsLossy(Format format)
{
	return format != FORMAT_FLAC && format != FORMAT_ALAC && format != FORMAT_IMAGE;
}


static bool
IsPortableVolume(const BString& folder)
{
	BEntry entry(folder.String());
	entry_ref ref;
	fs_info info;
	if (entry.GetRef(&ref) != B_OK || fs_stat_dev(ref.device, &info) != B_OK)
		return false;
	return strcmp(info.fsh_name, "bfs") != 0;
}


BString
ImagePath(const Album& album, const Output& output)
{
	// the album's folder as the first track would have it, then one file inside
	BString path(output.folder);
	const Track* first = NULL;
	for (const Track& track : album.tracks) {
		if (track.number >= 1) {
			first = &track;
			break;
		}
	}
	BString relative = first != NULL ? RelativePath(album, *first, "flac",
		IsPortableVolume(output.folder), output.names) : BString("image.flac");
	int32 slash = relative.FindLast('/');
	if (slash >= 0)
		relative.Truncate(slash);
	else
		relative = "";
	BString name(album.artist);
	name << " - " << album.title;
	if (album.discCount > 1)
		name << " (disc " << album.disc << ")";
	path << "/";
	if (!relative.IsEmpty())
		path << relative << "/";
	path << SafeName(name, IsPortableVolume(output.folder)) << ".flac";
	return path;
}


BString
OutputPath(const Album& album, const Track& track, const Output& output)
{
	if (output.format == FORMAT_IMAGE)
		return ImagePath(album, output);
	BString path(output.folder);
	path << "/" << RelativePath(album, track, Extension(output.format),
		IsPortableVolume(output.folder), output.names);
	return path;
}


static BString
Number(int32 value, int32 total)
{
	BString text;
	text << value << "/" << total;
	return text;
}


static int32
TrackTotal(const Album& album)
{
	return album.tracks.size() - (HasHiddenTrack(album.tracks) ? 1 : 0);
}


static void
HashSamples(uint64& hash, const void* data, size_t size)
{
	const uint8* bytes = static_cast<const uint8*>(data);
	for (size_t i = 0; i < size; i++)
		hash = (hash ^ bytes[i]) * 0x100000001b3ULL;
}


static status_t
CopyAudio(const BString& from, const BString& to, const std::atomic<bool>& cancel,
	const std::function<void(float)>& progress, uint64* hash = NULL)
{
	BFile source(from.String(), B_READ_ONLY);
	BFile target(to.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (source.InitCheck() != B_OK)
		return source.InitCheck();
	if (target.InitCheck() != B_OK)
		return target.InitCheck();

	off_t size = 0;
	source.GetSize(&size);
	off_t done = 0;
	std::vector<char> buffer(256 * 1024);
	while (done < size) {
		if (cancel)
			return B_CANCELED;
		ssize_t bytes = source.Read(buffer.data(), buffer.size());
		if (bytes <= 0)
			return bytes < 0 ? (status_t)bytes : B_IO_ERROR;
		if (hash != NULL) {
			if (done == 0 && (bytes < kWaveHeader || memcmp(&buffer[36], "data", 4) != 0))
				return B_BAD_DATA;
			HashSamples(*hash, &buffer[done == 0 ? kWaveHeader : 0],
				bytes - (done == 0 ? kWaveHeader : 0));
		}
		ssize_t written = target.Write(buffer.data(), bytes);
		if (written != bytes)
			return written < 0 ? (status_t)written : B_DEVICE_FULL;
		done += bytes;
		progress((float)done / size);
	}
	return B_OK;
}


// Decodes a file to CD-format samples, returning their length and hash.
static status_t
Decode(const BString& path, int64& length, uint64& hash, const std::atomic<bool>& cancel)
{
	length = 0;
	hash = kHashStart;
	BString errors;
	return RunProcess({ "ffmpeg", "-nostdin", "-v", "error", "-threads", "1", "-i", path,
		"-map", "0:a", "-ar", "44100", "-c:a", "pcm_s16le", "-f", "s16le", "-" },
		[&](const void* data, size_t size) {
			HashSamples(hash, data, size);
			length += size;
		}, &errors, &cancel);
}


static std::vector<BString>
EncodeArguments(const RipJob& job, const Track& track, const Output& output,
	const BString& wav, const BString& cover, const BString& target)
{
	const Album& album = job.album;
	std::vector<BString> arguments;

	if (output.format == FORMAT_MP3) {
		arguments = { "lame", "--quiet" };
		BString quality(output.quality);
		int32 space = quality.FindFirst(' ');
		if (space > 0) {
			arguments.push_back(BString().SetTo(quality, space));
			quality.Remove(0, space + 1);
		}
		arguments.push_back(quality);
		arguments.insert(arguments.end(), { job.id3v1 ? "--add-id3v2" : "--id3v2-only",
			"--id3v2-utf16", "--tt", track.title, "--ta", track.artist, "--tl", album.title,
			"--tn", Number(track.number, TrackTotal(album)) });
		auto frame = [&](const char* id, const BString& value) {
			if (!value.IsEmpty())
				arguments.insert(arguments.end(), { "--tv", BString(id) << "=" << value });
		};
		frame("TPE2", album.artist);
		frame("TCOM", track.composer);
		frame("TSRC", track.isrc);
		frame("TPOS", Number(album.disc, album.discCount));
		if (!album.year.IsEmpty()) {
			arguments.insert(arguments.end(), { "--ty", album.year });
			frame("TORY", album.year);
		}
		if (!album.genre.IsEmpty())
			arguments.insert(arguments.end(), { "--tg", album.genre });
		if (album.compilation)
			frame("TCMP", "1");
		frame("TXXX=RELEASEDATE", album.releaseDate);
		frame("TXXX=MusicBrainz Album Id", album.releaseID);
		frame("TXXX=MusicBrainz Release Group Id", album.releaseGroupID);
		arguments.insert(arguments.end(), { wav, target });
		return arguments;
	}

	if (output.format == FORMAT_FLAC) {
		arguments = { "flac", "--silent", "--force", "--verify", "--no-utf8-convert", "--best" };
		auto tag = [&](const char* name, const BString& value) {
			if (!value.IsEmpty())
				arguments.insert(arguments.end(), { "-T", BString(name) << "=" << value });
		};
		tag("TITLE", track.title);
		tag("ARTIST", track.artist);
		tag("ALBUM", album.title);
		tag("ALBUMARTIST", album.artist);
		tag("COMPOSER", track.composer);
		tag("ISRC", track.isrc);
		tag("TRACKNUMBER", BString() << track.number);
		tag("TRACKTOTAL", BString() << TrackTotal(album));
		tag("DISCNUMBER", BString() << album.disc);
		tag("DISCTOTAL", BString() << album.discCount);
		tag("DATE", album.year);
		tag("ORIGINALDATE", album.year);
		tag("RELEASEDATE", album.releaseDate);
		tag("GENRE", album.genre);
		tag("COMPILATION", album.compilation ? "1" : "");
		tag("MUSICBRAINZ_ALBUMID", album.releaseID);
		tag("MUSICBRAINZ_RELEASEGROUPID", album.releaseGroupID);
		if (!cover.IsEmpty())
			arguments.push_back(BString("--picture=") << cover);
		arguments.insert(arguments.end(), { "-o", target, wav });
		return arguments;
	}

	arguments = { "ffmpeg", "-nostdin", "-v", "error", "-y", "-i", wav };
	// arguments saved with a space between the option and its value
	auto quality = [&]() {
		BString text(output.quality);
		int32 space = text.FindFirst(' ');
		if (space > 0) {
			arguments.push_back(BString().SetTo(text, space));
			text.Remove(0, space + 1);
		}
		arguments.push_back(text);
	};
	if (output.format == FORMAT_VORBIS || output.format == FORMAT_OPUS) {
		// all their tags are added afterwards
		arguments.insert(arguments.end(), { "-map_metadata", "-1", "-c:a",
			output.format == FORMAT_VORBIS ? "libvorbis" : "libopus" });
		quality();
		arguments.insert(arguments.end(), { "-f", "ogg", target });
		return arguments;
	}
	if (!cover.IsEmpty()) {
		arguments.insert(arguments.end(), { "-i", cover, "-map", "0:a", "-map", "1:v",
			"-c:v", "copy", "-disposition:v", "attached_pic" });
	}
	if (output.format == FORMAT_AAC) {
		arguments.insert(arguments.end(), { "-c:a", "libfdk_aac" });
		quality();
	} else
		arguments.insert(arguments.end(), { "-c:a", "alac" });
	auto tag = [&](const char* name, const BString& value) {
		if (!value.IsEmpty())
			arguments.insert(arguments.end(), { "-metadata", BString(name) << "=" << value });
	};
	tag("title", track.title);
	tag("artist", track.artist);
	tag("album", album.title);
	tag("album_artist", album.artist);
	tag("composer", track.composer);
	tag("track", Number(track.number, TrackTotal(album)));
	tag("disc", Number(album.disc, album.discCount));
	tag("date", album.year);
	tag("genre", album.genre);
	tag("compilation", album.compilation ? "1" : "");
	arguments.insert(arguments.end(), { "-f", "ipod", target });
	return arguments;
}


// What the files are told about how they were ripped.
// the disc's layout as one line: the first track, then each offset as the rip had them
static BString
TocText(const RipJob& job)
{
	const std::vector<uint32> toc = TrimToc(job.toc, job.firstTrack);
	if (toc.empty())
		return BString();
	BString text;
	text << job.firstTrack;
	for (uint32 offset : toc)
		text << ":" << offset;
	return text;
}


static const size_t kDrivesToAgree = 3;		// and of at least two makes


// ReplayGain 2.0: the gain that brings the loudness to -18 LUFS, and the peak; Opus players
// read its own R128 fields instead, in 1/256 dB relative to -23 LUFS
static void
AddGainFields(TagFields& fields, const char* kind, double lufs, double peak, Format format)
{
	BString gain;
	gain.SetToFormat("%.2f dB", ReplayGainFor(lufs));
	BString level;
	level.SetToFormat("%.6f", peak);
	fields.push_back({ BString("REPLAYGAIN_") << kind << "_GAIN", gain });
	fields.push_back({ BString("REPLAYGAIN_") << kind << "_PEAK", level });
	fields.push_back({ BString("REPLAYGAIN_REFERENCE_LOUDNESS"), BString("-18.00 LUFS") });
	if (format == FORMAT_OPUS) {
		BString r128;
		r128.SetToFormat("%d", (int)lrint((-23.0 - lufs) * 256));
		fields.push_back({ BString("R128_") << kind << "_GAIN", r128 });
	}
}


// what makes a drive's reading independent of another's: the maker's chipset family
static BString
MakerOf(const BString& drive)
{
	BString name(drive);
	name.ToLower();
	if (name.StartsWith("hl-dt-st") || name.StartsWith("hp ") || name.StartsWith("lg"))
		return "LG";
	if (name.StartsWith("tsst") || name.StartsWith("toshiba") || name.StartsWith("samsung"))
		return "TSST";
	if (name.StartsWith("optiarc") || name.StartsWith("sony") || name.StartsWith("nec"))
		return "Optiarc";
	if (name.StartsWith("plds") || name.StartsWith("atapi") || name.StartsWith("asus")
			|| name.StartsWith("lite") || name.StartsWith("philips"))
		return "LiteOn";
	int32 space = name.FindFirst(' ');
	if (space > 0)
		name.Truncate(space);
	return name;
}


struct RipFacts {
	BString	source;		// where a substituted track's audio came from
	BString	toc;		// the disc's layout, for checking the track later
	int32	drivesAgree = 0;	// drives that read it identically, when no database could say
	BString	method;
	BString	check;
	BString	crc;
	BString	drive;
	BString	disc;
	BString	quality;	// the encoder setting, for lossy formats
	int32	arConfidence = -1;	// AccurateRip's, when the track matched
	int32	ctdbConfidence = -1;	// the CUETools Database's
	int32	repairedSectors = 0;	// damaged sectors mended with its recovery data
	bool	arMismatch = false;
	bool	offsetApplied = false;
	int32	offset = 0;
	time_t	date = 0;
};


// Attributes are made one thread at a time. With several discs finishing together, many threads
// creating attributes on one volume at once brought Haiku's filesystem down with "vnode already
// exists" (2026-12-18); one at a time costs nothing measurable.
static std::mutex sAttributeLock;


// What the user made of an old file, other than what describes how this one was read.
static void
CarryOverAttributes(const BString& oldPath, const BString& newPath)
{
	std::lock_guard<std::mutex> lock(sAttributeLock);
	BNode from(oldPath.String());
	BNode to(newPath.String());
	if (from.InitCheck() != B_OK || to.InitCheck() != B_OK)
		return;
	char name[B_ATTR_NAME_LENGTH];
	from.RewindAttrs();
	while (from.GetNextAttrName(name) == B_OK) {
		if (strncmp(name, "Rip:", 4) == 0 || strncmp(name, "BEOS:", 5) == 0
				|| strcmp(name, "Audio:Bitrate") == 0 || strcmp(name, "Media:Length") == 0
				|| strcmp(name, "Audio:Length") == 0)
			continue;
		attr_info info;
		if (from.GetAttrInfo(name, &info) != B_OK || info.size <= 0 || info.size > (1 << 20))
			continue;
		std::vector<char> buffer((size_t)info.size);
		if (from.ReadAttr(name, info.type, 0, buffer.data(), buffer.size())
				== (ssize_t)buffer.size())
			to.WriteAttr(name, info.type, 0, buffer.data(), buffer.size());
	}
}


// Returns false if the volume refused any attribute.
static bool
WriteAttributes(const BString& path, const Album& album, const Track& track, Format format,
	const RipFacts& facts, bool extraTags, bool bothNames)
{
	std::lock_guard<std::mutex> lock(sAttributeLock);
	BNode node(path.String());
	if (node.InitCheck() != B_OK)
		return false;

	bool complete = true;
	// every attribute goes under its name in Haiku's audio file type and, unless switched
	// off, under the other prefix too
	auto twin = [](const char* name) {
		BString other(name);
		if (other.StartsWith("Audio:"))
			other.ReplaceFirst("Audio:", "Media:");
		else
			other.ReplaceFirst("Media:", "Audio:");
		return other;
	};
	auto text = [&](const char* name, const BString& value) {
		if (value.IsEmpty())
			return;
		if (node.WriteAttrString(name, &value) != B_OK
				|| (bothNames && node.WriteAttrString(twin(name).String(), &value) != B_OK))
			complete = false;
	};
	auto write = [&](const char* name, type_code type, const void* data, size_t size) {
		if (node.WriteAttr(name, type, 0, data, size) != (ssize_t)size
				|| (bothNames && node.WriteAttr(twin(name).String(), type, 0, data, size)
					!= (ssize_t)size))
			complete = false;
	};
	auto number = [&](const char* name, int32 value) {
		if (value > 0)
			write(name, B_INT32_TYPE, &value, sizeof(value));
	};
	text("Media:Title", track.title);
	text("Audio:Artist", track.artist);
	text("Audio:Album", album.title);
	text("Audio:AlbumArtist", album.artist);
	text("Audio:Composer", track.composer);
	text("Audio:ISRC", track.isrc);
	text("Media:Genre", album.genre);
	text("Audio:ReleaseDate", album.releaseDate);
	number("Media:Year", atoi(album.year.String()));
	// not through number(), which drops zero, and track 0 is real
	int32 trackNumber = track.number;
	write("Audio:Track", B_INT32_TYPE, &trackNumber, sizeof(trackNumber));
	number("Audio:Disc", album.disc);
	// the totals let a folder be checked for missing tracks
	auto single = [&](const char* name, int32 value) {
		if (value > 0 && node.WriteAttr(name, B_INT32_TYPE, 0, &value, sizeof(value))
				!= (ssize_t)sizeof(value))
			complete = false;
	};
	number("Audio:Discs", album.discCount);
	number("Audio:Tracks", (int32)album.tracks.size());
	int64 length = track.length;
	write("Media:Length", B_INT64_TYPE, &length, sizeof(length));
	// the average bitrate of the file as written, in bits per second
	off_t fileSize = 0;
	if (length > 0 && node.GetSize(&fileSize) == B_OK && fileSize > 0)
		single("Audio:Bitrate", (int32)((double)fileSize * 8e6 / (double)length));

	// how the file came to be, apart from what it is
	// the IDs have one name each, shared with Pantry
	auto id = [&](const char* name, const BString& value) {
		if (!value.IsEmpty() && node.WriteAttrString(name, &value) != B_OK)
			complete = false;
	};
	id("MusicBrainz:ReleaseID", album.releaseID);
	id("MusicBrainz:ReleaseGroupID", album.releaseGroupID);
	if (extraTags) {
		id("MusicBrainz:RecordingID", track.recordingID);
		id("MusicBrainz:TrackID", track.trackID);
		id("MusicBrainz:ArtistID", track.artistID);
		id("MusicBrainz:AlbumArtistID", album.artistID);
	}

	text("Rip:Check", facts.check);
	if (facts.arConfidence >= 0) {
		text("Rip:AccurateRip", "Verified");
		node.WriteAttr("Rip:AccurateRipConfidence", B_INT32_TYPE, 0, &facts.arConfidence,
			sizeof(facts.arConfidence));
	}
	if (facts.ctdbConfidence >= 0) {
		text("Rip:CTDB", "Verified");
		node.WriteAttr("Rip:CTDBConfidence", B_INT32_TYPE, 0, &facts.ctdbConfidence,
			sizeof(facts.ctdbConfidence));
	}
	if (facts.repairedSectors > 0) {
		node.WriteAttr("Rip:Repaired", B_INT32_TYPE, 0, &facts.repairedSectors,
			sizeof(facts.repairedSectors));
	}
	if (facts.drivesAgree > 0) {
		node.WriteAttr("Rip:DrivesAgree", B_INT32_TYPE, 0, &facts.drivesAgree,
			sizeof(facts.drivesAgree));
	}
	text("Rip:TOC", facts.toc);
	text("Rip:Source", facts.source);
	text("Rip:Method", facts.method);
	text("Rip:CRC", facts.crc);
	text("Rip:Drive", facts.drive);
	text("Rip:DiscID", facts.disc);
	text("Rip:Quality", facts.quality);
	text("Rip:Tool", BString("CD Masher ") << CDMASHER_VERSION);
	if (facts.offsetApplied && node.WriteAttr("Rip:Offset", B_INT32_TYPE, 0, &facts.offset,
			sizeof(facts.offset)) != sizeof(facts.offset))
		complete = false;
	if (node.WriteAttr("Rip:Date", B_TIME_TYPE, 0, &facts.date, sizeof(facts.date))
			!= sizeof(facts.date))
		complete = false;

	static const char* kTypes[] = { "audio/mpeg", "audio/x-flac", "audio/mp4", "audio/mp4",
		"audio/ogg", "audio/ogg" };
	if (BNodeInfo(&node).SetType(kTypes[format]) != B_OK)
		complete = false;
	return complete;
}


static const char*
ImageType(const BString& path)
{
	uint8 magic[4] = {};
	BFile(path.String(), B_READ_ONLY).Read(magic, sizeof(magic));
	if (magic[0] == 0xff && magic[1] == 0xd8)
		return "image/jpeg";
	if (memcmp(magic, "\x89PNG", 4) == 0)
		return "image/png";
	return NULL;
}


// Writes the cover as a JPEG no larger than edge pixels, at a quality in percent.
static bool
WriteJPEG(const BString& cover, int edge, int quality, const BString& target,
	const std::atomic<bool>& cancel)
{
	BString scale;
	scale.SetToFormat("scale='min(%d,iw)':'min(%d,ih)':force_original_aspect_ratio=decrease",
		edge, edge);
	// ffmpeg's scale runs from 2 (best) to 31
	BString level;
	level << std::max(2, std::min(31, 2 + (100 - quality) * 29 / 100));
	return RunProcess({ "ffmpeg", "-nostdin", "-v", "error", "-y", "-i", cover, "-vf", scale,
		"-frames:v", "1", "-pix_fmt", "yuvj420p", "-q:v", level, target }, nullptr, NULL,
		&cancel) == B_OK;
}


// Copies the cover into the work folder, converting it only when a size limit
// or its file type requires that. A limit of 0 keeps the original. A cover that is
// still over maxBytes (or the largest a file can hold) is re-encoded, first at lower
// qualities, then smaller.
static BString
PrepareCover(const BString& cover, int limit, const BString& workFolder, const char* name,
	const std::atomic<bool>& cancel, int quality = 95, off_t maxBytes = 0)
{
	off_t size = 0;
	if (cover.IsEmpty() || BEntry(cover.String()).GetSize(&size) != B_OK)
		return "";

	const char* type = ImageType(cover);
	BString target(workFolder);
	target << "/" << name;
	bool fits = limit == 0;
	if (!fits) {
		BBitmap* bitmap = BTranslationUtils::GetBitmap(cover.String());
		fits = bitmap != NULL && bitmap->Bounds().IntegerWidth() < limit
			&& bitmap->Bounds().IntegerHeight() < limit;
		delete bitmap;
	}
	const off_t most = maxBytes > 0 ? std::min(maxBytes, kMaxCoverSize) : kMaxCoverSize;
	if (fits && type != NULL && size <= most) {
		// the copy has a name that flac's --picture option can't misread
		target << (strcmp(type, "image/png") == 0 ? ".png" : ".jpg");
		return CopyAudio(cover, target, cancel, [](float) {}) == B_OK ? target : BString();
	}

	target << ".jpg";
	int edge = limit > 0 ? limit : kLargestEdge;
	if (limit == 0) {
		// shrinking starts from the picture's own size, not from far above it
		BBitmap* bitmap = BTranslationUtils::GetBitmap(cover.String());
		if (bitmap != NULL) {
			edge = std::min(edge, std::max(bitmap->Bounds().IntegerWidth(),
				bitmap->Bounds().IntegerHeight()) + 1);
			delete bitmap;
		}
	}
	int level = quality;
	for (int attempt = 0; attempt < 12; attempt++) {
		if (!WriteJPEG(cover, edge, level, target, cancel))
			return "";
		BEntry entry(target.String());
		off_t made = 0;
		if (entry.GetSize(&made) != B_OK || made <= most || cancel)
			break;
		if (level > 70)
			level -= 10;
		else
			edge = std::max(300, edge * 80 / 100);
	}
	return target;
}


// Whether the file holds a picture that ffprobe can read.
static bool
HasPicture(const BString& file)
{
	BString found;
	RunProcess({ "ffprobe", "-v", "error", "-select_streams", "v", "-show_entries",
		"stream=codec_name", "-of", "csv=p=0", file }, [&](const void* data, size_t size) {
		found.Append((const char*)data, size);
	}, NULL, NULL);
	found.Trim();
	return found == "mjpeg" || found == "png" || found == "bmp";
}


// LAME only embeds pictures up to 128 KB, so the picture frame is added to its
// ID3v2.3 tag here. The audio that follows the tag is untouched.
static status_t
AttachPicture(const BString& mp3, const BString& picture)
{
	BFile source(mp3.String(), B_READ_ONLY);
	BFile image(picture.String(), B_READ_ONLY);
	off_t size = 0;
	off_t imageSize = 0;
	if (source.GetSize(&size) != B_OK || image.GetSize(&imageSize) != B_OK)
		return B_IO_ERROR;

	std::vector<uint8> data(size);
	std::vector<uint8> pixels(imageSize);
	if (source.Read(data.data(), size) != size
		|| image.Read(pixels.data(), imageSize) != imageSize)
		return B_IO_ERROR;
	if (size < 10 || memcmp(data.data(), "ID3\3", 4) != 0 || data[5] != 0)
		return B_BAD_DATA;

	const char* type = ImageType(picture);
	if (type == NULL)
		return B_BAD_DATA;

	// text encoding, MIME type, "front cover", empty description, picture
	std::vector<uint8> body = { 0 };
	body.insert(body.end(), type, type + strlen(type) + 1);
	body.push_back(3);
	body.push_back(0);
	body.insert(body.end(), pixels.begin(), pixels.end());

	std::vector<uint8> frame = { 'A', 'P', 'I', 'C' };
	for (int shift = 24; shift >= 0; shift -= 8)
		frame.push_back(body.size() >> shift);
	frame.push_back(0);
	frame.push_back(0);
	frame.insert(frame.end(), body.begin(), body.end());

	// the tag size uses seven bits per byte
	uint32 tagSize = data[6] << 21 | data[7] << 14 | data[8] << 7 | data[9];
	tagSize += frame.size();
	for (int i = 0; i < 4; i++)
		data[6 + i] = (tagSize >> (7 * (3 - i))) & 0x7f;
	data.insert(data.begin() + 10, frame.begin(), frame.end());

	BFile target(mp3.String(), B_WRITE_ONLY | B_ERASE_FILE);
	if (target.InitCheck() != B_OK)
		return target.InitCheck();
	ssize_t written = target.Write(data.data(), data.size());
	return written == (ssize_t)data.size() ? B_OK : B_IO_ERROR;
}


enum TrackStage {
	STAGE_IDLE,
	STAGE_READING,
	STAGE_WAITING,
	STAGE_ENCODING,
	STAGE_FINISHED
};


// A track that has been read. Its outputs are encoded independently, and the
// last one to finish removes the temporary audio.
// what the report should say about a carefully read track
static std::vector<BString>
CarefulNotes(const CarefulResult& result)
{
	std::vector<BString> notes;
	// one time stands for each stretch of trouble
	auto times = [](const std::set<long>& sectors) {
		BString places;
		long previous = -1000;
		int32 shown = 0;
		for (long sector : sectors) {
			if (sector - previous > 5 * 75 && shown++ < 5) {
				BString place;
				place.SetToFormat("%ld:%02ld", sector / (75 * 60), (sector / 75) % 60);
				places << (places.IsEmpty() ? "" : ", ") << place;
			}
			previous = sector;
		}
		return places;
	};
	if (!result.skipped.empty()) {
		BString note;
		note.SetToFormat(B_TRANSLATE("uncertain: paranoia gave up on parts of it, near %s. "
			"Listen before keeping it."), times(result.skipped).String());
		notes.push_back(note);
	}
	if (!result.disputed.empty()) {
		BString note;
		note.SetToFormat(B_TRANSLATE("uncertain: separate reads disagreed with the result "
			"near %s. Listen before keeping it."), times(result.disputed).String());
		notes.push_back(note);
	}
	if (!result.positionConfirmed) {
		notes.push_back(B_TRANSLATE("uncertain: separate reads couldn't confirm where "
			"the audio starts and ends."));
	}
	if (result.readErrors > 0) {
		BString note;
		note.SetToFormat(B_TRANSLATE("read errors while reading: %d."),
			(int)result.readErrors);
		notes.push_back(note);
	}
	return notes;
}


// where the unreadable frames of a track lie, as times in it: "0:23-0:25, 0:30"
static BString
FrameRanges(const std::vector<int32>& frames, int32 origin)
{
	BString places;
	int32 shown = 0;
	for (size_t k = 0; k < frames.size() && shown < 3;) {
		size_t end = k;
		while (end + 1 < frames.size() && frames[end + 1] - frames[end] <= 75)
			end++;
		const int32 from = (frames[k] - origin) / 75;
		const int32 to = (frames[end] - origin) / 75;
		BString one;
		if (to > from) {
			one.SetToFormat("%d:%02d-%d:%02d", (int)(from / 60), (int)(from % 60), (int)(to / 60),
				(int)(to % 60));
		} else
			one.SetToFormat("%d:%02d", (int)(from / 60), (int)(from % 60));
		places << (places.IsEmpty() ? "" : ", ") << one;
		shown++;
		k = end + 1;
	}
	return places;
}


// when and where reading paused, to tell what the drive was doing
static BString
PauseDetails(const ReadProblems& problems, bigtime_t jobStarted, bool firstRead)
{
	BString details;
	const size_t most = 6;
	for (size_t i = 0; i < problems.where.size() && i < most; i++) {
		const ReadPause& pause = problems.where[i];
		BString one;
		one.SetToFormat(B_TRANSLATE("paused %.1f s at %d:%02d in the track, %.1f s after "
			"its reading began"), pause.length / 1e6, (int)(pause.second / 60),
			(int)(pause.second % 60), pause.after / 1e6);
		details << (details.IsEmpty() ? "" : "; ") << one;
	}
	if (details.IsEmpty())
		return details;
	if (problems.where.size() > most)
		details << "; " << B_TRANSLATE("and more");
	if (firstRead) {
		BString start;
		start.SetToFormat(B_TRANSLATE(". The first request came %.1f s after the drive was "
			"told to start and took %.1f s"), (problems.began - jobStarted) / 1e6,
			problems.firstRequest / 1e6);
		details << start;
	}
	details << ".";
	return details;
}


// The whole-disc image is built while the tracks are read: each one's audio is added to a raw
// file in order, and the file is encoded once the last track is in.
struct ImageBuild {
	BFile		file;
	BString		raw;
	uint64		hash = kHashStart;
	int64		length = 0;		// bytes
	uint32		crc = 0xffffffff;
	bool		ok = true;
	int32		tracks = 0;
};


// CTDB leaves out the first stride of the first track and the last stride of the last, where
// drives disagree about the audio next to the lead-in and lead-out. So for those two tracks
// the database's CRC is of the samples without them, and the plain CRC can never match.
// The stride is in stereo samples (10 sectors); the last one is the stride plus whatever of
// the disc's length is left over after whole strides.
static int32
CTDBMatchTrack(const CTDBDisc& ctdb, int32 number, int32 tracks, const BString& wav,
	uint32 plain)
{
	int32 total = CTDBMatch(ctdb, number, plain);
	const bool first = number == 0;
	const bool last = number == tracks - 1;
	if (!first && !last)
		return total;
	for (const CTDBEntry& entry : ctdb.entries) {
		if (number >= (int32)entry.trackCRCs.size() || entry.stride < 1
				|| entry.trackCRCs[number] == plain)
			continue;
		int64 skipStart = 0;
		int64 skipEnd = 0;
		if (first)
			skipStart = (int64)entry.stride * 4;
		if (last) {
			// the disc's length in sectors is the last number of its table of contents
			int32 colon = entry.toc.FindLast(':');
			int64 sectors = atoll(entry.toc.String() + (colon < 0 ? 0 : colon + 1));
			int64 firstSector = atoll(entry.toc.String());
			int64 samples = (sectors - firstSector) * 588;
			skipEnd = (entry.stride + samples % entry.stride) * 4;
		}
		uint32 crc;
		if (SamplesCRCTrimmed(wav, skipStart, skipEnd, crc) && crc == entry.trackCRCs[number])
			total = (total < 0 ? 0 : total) + entry.confidence;
	}
	return total;
}


static void
Crc32Update(uint32& crc, const uint8* data, size_t size)
{
	static uint32 table[256];
	static bool made = false;
	if (!made) {
		for (uint32 i = 0; i < 256; i++) {
			uint32 value = i;
			for (int bit = 0; bit < 8; bit++)
				value = value & 1 ? 0xedb88320 ^ (value >> 1) : value >> 1;
			table[i] = value;
		}
		made = true;
	}
	for (size_t i = 0; i < size; i++)
		crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
}


static bool
AppendToImage(ImageBuild& image, const BString& wav)
{
	BFile in(wav.String(), B_READ_ONLY);
	if (in.InitCheck() != B_OK || in.Seek(kWaveHeader, SEEK_SET) != kWaveHeader)
		return false;
	std::vector<uint8> buffer(256 * 1024);
	ssize_t bytes;
	while ((bytes = in.Read(buffer.data(), buffer.size())) > 0) {
		HashSamples(image.hash, buffer.data(), bytes);
		Crc32Update(image.crc, buffer.data(), bytes);
		if (image.file.Write(buffer.data(), bytes) != bytes)
			return false;
		image.length += bytes;
	}
	return bytes == 0;
}


struct TrackWork {
	int32		index;
	BString		wav;
	int64		length = 0;		// of the samples, as read from the disc
	uint64		hash = kHashStart;
	int32		outputs = 0;
	int32		remaining = 0;	// guarded by the state's lock, like "failed"
	bool		failed = false;
	bool		uncertain = false;	// careful reading couldn't vouch for the audio
	bool		repaired = false;	// mended with the CTDB recovery data
	int32		arState = 0;	// 1 matched AccurateRip, 2 didn't
	int32		ctdbState = 0;	// 1 matched the CUETools Database
	int32		driveAgree = 0;	// drives that read it identically, when no database could say
	std::vector<Format>	failedFormats;	// guarded by the state's lock
};


struct EncodeTask {
	TrackWork*		work;
	const Output*	output;
};


// What the reader and the workers share. Everything below the lock is guarded by it.
struct RipState {
	RipState(const RipJob& job, const BMessenger& target, const std::atomic<bool>& cancel)
		:
		job(job),
		target(target),
		cancel(cancel),
		fraction(job.album.tracks.size(), 0),
		stage(job.album.tracks.size(), STAGE_IDLE),
		reports(job.album.tracks.size()),
		alertReports(job.album.tracks.size()),
		pauseNotes(job.album.tracks.size()),
		logs(job.album.tracks.size()),
		loud(job.album.tracks.size()),
		arSet(job.album.tracks.size(), -1),
		offsetShift(job.album.tracks.size(), 0),
		hasShift(job.album.tracks.size(), 0)
	{
	}

	const RipJob&				job;
	const BMessenger&			target;
	const std::atomic<bool>&	cancel;
	BString						mp3Cover;
	BString						losslessCover;
	BString						cover;
	port_id						tasks = -1;
	sem_id						slots = -1;		// tracks that may be in flight

	BLocker						folderLock;		// one cover file and layout per folder

	BLocker						lock;
	std::vector<float>			fraction;
	std::vector<TrackStage>		stage;
	std::vector<BString>		reports;		// kept per track, to report in order
	std::vector<BString>		alertReports;	// the part of that which the end alert repeats
	std::vector<BString>		pauseNotes;		// short, shown in the alert only if unverified
	std::vector<TrackLog>		logs;
	std::set<int32>				troubled;	// tracks ordinary reading struggled with
	std::set<int32>				problems;	// tracks that failed or stayed uncertain
	std::set<int32>				arMismatches;
	std::vector<Loudness>		loud;			// how loud each track is, for ReplayGain
	std::vector<int32>			arSet;			// the set of rips each track matched, or -1
	std::set<int32>				mismatchOnly;	// tracks whose only trouble is a database mismatch
	std::vector<int32>			offsetShift;	// a shift of the audio some submission matches
	std::vector<char>			hasShift;
	std::set<int32>				autoRedo;		// tracks that should be read again, carefully
	std::set<int32>				autoRedoReading;	// of those, the ones the drive had trouble reading
	std::set<int32>				verifiedTracks;	// matched AccurateRip or CTDB
	std::set<int32>				checkedTracks;	// one of them had something to compare
	BString						discReport;		// report lines that belong to no track
	BString						quietNotes;		// the same, for the log only
	BString						imageNote;		// how the whole-disc image went, for the log
	BString						imagePath;
	std::vector<RetryEntry>		retained;	// failed encodes whose audio was kept
	int32						arState = 0;	// 1 not in the database, 2 lookup failed, 3 found
	int32						arVerified = 0;
	int32						arTotal = 0;
	int32						arLowest = 0;
	int32						mergeDrives = 0;	// drives whose reads of a doubtful track are kept
	int32						ctdbState = 0;	// 1 not in the database, 2 lookup failed, 3 found
	int32						ctdbVerified = 0;
	int32						ctdbTotal = 0;
	int32						ctdbLowest = 0;
	int32						repairedTracks = 0;
	int32						repairedSectors = 0;
	time_t						startedAt = 0;
	std::map<std::pair<int32, int32>, BString> saved;	// by track and format
	std::map<std::pair<int32, int32>, BString> kept;	// files that were already there
	int32						total = 0;
	int32						ok = 0;
	int32						failed = 0;
	int32						skipped = 0;
	int32						uncertain = 0;	// tracks
	bool						readingDone = false;
	bigtime_t					encodingTime = 0;
	double						readSpeed = 0;		// fastest, bytes per second
	double						encodeSpeed = 0;	// fastest file, times playback
	int32						encodeFormat = -1;
	double						readingNow = 0;		// bytes per second, 0 when idle
	double						latestEncode = 0;	// times playback
	int32						latestFormat = -1;
	int32						activeEncoders = 0;

	// the lock must be held
	void AddSpeeds(BMessage& message) const
	{
		message.AddDouble("read speed", readSpeed);
		message.AddDouble("encode speed", encodeSpeed);
		message.AddInt32("encode format", encodeFormat);
		message.AddDouble("reading now", readingNow);
		message.AddDouble("latest encode", latestEncode);
		message.AddInt32("latest format", latestFormat);
		message.AddInt32("active encoders", activeEncoders);
	}

	void ReadRate(double bytesPerSecond, bool sustained)
	{
		BAutolock locker(lock);
		if (sustained)
			readSpeed = std::max(readSpeed, bytesPerSecond);
		else
			readingNow = bytesPerSecond;
	}

	void EncodeRate(double timesPlayback, Format format)
	{
		BAutolock locker(lock);
		latestEncode = timesPlayback;
		latestFormat = format;
		if (timesPlayback > encodeSpeed) {
			encodeSpeed = timesPlayback;
			encodeFormat = format;
		}
	}

	void CountActive(int32 change)
	{
		BAutolock locker(lock);
		activeEncoders += change;
	}

	void Log(int32 index, const Output& output, const BString& result, bool attempted = true)
	{
		BAutolock locker(lock);
		logs[index].files.push_back({ OutputPath(job.album, job.album.tracks[index], output),
			output.format, result, attempted });
	}

	// a short line for the alert at the end; the log has the long version
	void ReportAlert(int32 index, const BString& text)
	{
		BAutolock locker(lock);
		const Track& track = job.album.tracks[index];
		alertReports[index] << track.number << ". " << track.title << ": " << text << "\n";
	}

	// logOnly: for the rip log, not for the alert at the end
	void Report(int32 index, const BString& reason, bool logOnly = false)
	{
		BAutolock locker(lock);
		if (index < 0) {
			discReport << reason << "\n";	// about the disc, not a track
			return;
		}
		const Track& track = job.album.tracks[index];
		BString line;
		line << track.number << ". " << track.title << ": " << reason << "\n";
		reports[index] << line;
		if (!logOnly)
			alertReports[index] << line;
	}

	void Progress(int32 index, TrackStage newStage, const BString& status, float part)
	{
		BMessage message(kMsgRipProgress);
		{
			BAutolock locker(lock);
			stage[index] = newStage;
			fraction[index] = part;

			float done = 0;
			int32 reading = -1, waiting = 0, encoding = 0, finished = 0;
			int32 readingIndex = -1;
			for (size_t i = 0; i < stage.size(); i++) {
				done += fraction[i];
				if (stage[i] == STAGE_READING) {
					reading = job.album.tracks[i].number;
					readingIndex = i;
				} else if (stage[i] == STAGE_WAITING)
					waiting++;
				else if (stage[i] == STAGE_ENCODING)
					encoding++;
				else if (stage[i] == STAGE_FINISHED)
					finished++;
			}

			BString summary;
			if (reading >= 0)
				summary.SetToFormat(B_TRANSLATE("Reading track %d"), (int)reading);
			else if (readingDone)
				summary = B_TRANSLATE("Disc read");
			BString counts;
			counts.SetToFormat(B_TRANSLATE("encoding %d, waiting %d, finished %d of %d"),
				(int)encoding, (int)waiting, (int)finished, (int)total);
			if (!summary.IsEmpty())
				summary << " · ";
			summary << counts;

			message.AddInt32("track", index);
			message.AddInt32("reading index", readingIndex);
			// reading is the first 60% of a track's share of the job
			message.AddFloat("read part",
				readingIndex >= 0 ? fraction[readingIndex] / 0.6f : 0);
			message.AddBool("reading done", readingDone);
			message.AddString("status", status);
			if ((job.careful || job.recover) && newStage == STAGE_READING)
				message.AddString("stage", status);
			message.AddFloat("done", total > 0 ? done / total : 0);
			message.AddString("summary", summary);
			AddSpeeds(message);
		}
		// never wait on the window: it may be waiting for this job to stop
		target.SendMessage(&message, (BHandler*)NULL, 0);
	}
};


// On the same drive as the output, so a finished file only has to be renamed, and at the top of
// that drive, so it isn't among the music. Each job has its own, named for its drive: another rip
// finishing must not remove the folder this one's next file is about to be made in.
static BString
WorkingRoot(const Output& output)
{
	const dev_t device = dev_for_path(output.folder.String());
	if (device >= 0) {
		BDirectory top;
		BPath path;
		if (BVolume(device).GetRootDirectory(&top) == B_OK && path.SetTo(&top, NULL) == B_OK) {
			BString root(path.Path());
			root << "/.cdmasher-work";
			// another thread may make it first, which fails create_directory() for this one
			if (!BEntry(root.String()).Exists())
				create_directory(root.String(), 0755);
			if (BEntry(root.String()).Exists())
				return root;
		}
	}
	// the top of the drive can't be written to: the output folder is next best
	return BString(output.folder) << "/.cdmasher-work";
}


static BString
WorkingFolder(const RipJob& job, const Output& output)
{
	BString folder = WorkingRoot(output);
	BString drive(job.device);
	for (int32 i = 0; i < drive.Length(); i++) {
		const char c = drive[i];
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')))
			drive.SetByteAt(i, '_');
	}
	if (!drive.IsEmpty())
		folder << "/" << drive;
	return folder;
}


// The job's folder goes, and the drive's common one with it when nothing else is using it.
static void
RemoveWorkingFolder(const RipJob& job, const Output& output)
{
	BEntry(WorkingFolder(job, output).String()).Remove();
	BEntry(WorkingRoot(output).String()).Remove();
}


static void
EncodeOutput(RipState& state, TrackWork& work, const Output& output)
{
	const RipJob& job = state.job;
	const std::atomic<bool>& cancel = state.cancel;
	const Track& track = job.album.tracks[work.index];
	const char* extension = Extension(output.format);

	int32 left;
	{
		BAutolock locker(state.lock);
		left = work.remaining;
	}
	state.Progress(work.index, STAGE_ENCODING, B_TRANSLATE("Encoding"),
		0.6f + 0.4f * (work.outputs - left) / work.outputs);

	BString path = OutputPath(job.album, track, output);
	BString folder(path);
	folder.Truncate(folder.FindLast('/'));
	// Each file is finished outside its album folder and then moved in. Made inside
	// it, a file replacing another leaves an open Tracker window calling it generic.
	BString working = WorkingFolder(job, output);
	// unique to this track and thread, and with the extension the tools expect
	BString partial(working);
	partial << "/" << work.index << "-" << find_thread(NULL) << "." << extension;

	BString errors;
	status_t status;
	{
		// create_directory() fails if another thread makes the same folder meanwhile
		BAutolock folderLocker(state.folderLock);
		status = create_directory(folder.String(), 0755);
		if (status == B_OK)
			status = create_directory(working.String(), 0755);
	}
	if (status == B_OK) {
		// MP3, Vorbis and Opus get their covers after encoding
		BString embedded;
		if (output.format == FORMAT_AAC)
			embedded = state.mp3Cover;
		else if (!IsLossy(output.format))
			embedded = state.losslessCover;
		state.CountActive(1);
		state.Progress(work.index, STAGE_ENCODING, B_TRANSLATE("Encoding"),
			0.6f + 0.4f * (work.outputs - left) / work.outputs);
		bigtime_t encodeStart = system_time();
		status = RunProcess(EncodeArguments(job, track, output, work.wav, embedded,
			partial), nullptr, &errors, &cancel);
		bigtime_t took = system_time() - encodeStart;
		state.CountActive(-1);
		if (status == B_OK && took > 0) {
			state.EncodeRate((double)work.length / kBytesPerSecond * 1000000 / took,
				output.format);
		}
	}
	if (status == B_OK && BEntry("/tmp/cdmasher-fail-encode").Exists()) {
		status = B_ERROR;	// test switch: pretend the encoder failed
		errors = "test failure";
	}
	if (status == B_OK && output.format == FORMAT_MP3 && !state.mp3Cover.IsEmpty())
		status = AttachPicture(partial, state.mp3Cover);
	TagFields fields;
	fields.push_back({ BString("CDMASHER_TOC"), TocText(job) });
	{
		BAutolock locker(state.lock);
		const Loudness& loud = state.loud[work.index];
		if (loud.valid) {
			const double lufs = IntegratedLoudness({ &loud });
			if (lufs > -1000)
				AddGainFields(fields, "TRACK", lufs, loud.peak, output.format);
		}
	}
	if (status == B_OK && !WriteExtraTags(partial, job.album, track, TrackTotal(job.album),
			output.format, state.mp3Cover, job.extraTags, fields)) {
		status = B_IO_ERROR;
		errors = B_TRANSLATE("the tags couldn't be written");
	}

	// the cover should be in the file, and readable by a player's own tools; the audio is
	// fine either way, so a doubt is only reported
	if (status == B_OK && output.format != FORMAT_VORBIS && output.format != FORMAT_OPUS
			&& !(IsLossy(output.format) ? state.mp3Cover : state.losslessCover).IsEmpty()
			&& !HasPicture(partial))
		state.Report(work.index, BString(extension) << ": "
			<< B_TRANSLATE("the cover couldn't be read back from the file"));

	int64 length = 0;
	uint64 hash = 0;
	if (status == B_OK)
		status = Decode(partial, length, hash, cancel);
	if (status == B_OK) {
		if (IsLossy(output.format)) {
			if (llabs(length - work.length) > kBytesPerSecond / 4) {
				status = B_BAD_DATA;
				errors = B_TRANSLATE("the encoded file has the wrong length");
			}
		} else if (length != work.length || hash != work.hash) {
			status = B_BAD_DATA;
			errors = B_TRANSLATE("the audio doesn't match what was read");
		}
	}

	bool attributes = true;
	if (status == B_OK) {
		RipFacts facts;
		{
			BAutolock locker(state.lock);
			const TrackLog& log = state.logs[work.index];
			facts.arConfidence = log.arConfidence;
			facts.ctdbConfidence = log.ctdbConfidence;
			facts.repairedSectors = log.repairedSectors;
			facts.arMismatch = log.arMismatch;
			facts.method = log.method.StartsWith("careful") ? "Careful"
				: log.method.StartsWith("directly") ? "Direct"
				: log.method.StartsWith("substituted") ? "Substituted" : "CD file system";
			facts.check = facts.method == "Careful"
				? (work.uncertain ? "Uncertain" : "Second read agreed") : "Single read";
			if (facts.method == "Substituted") {
				facts.check = "Substituted";
				facts.source = log.method;
				facts.source.RemoveFirst("substituted from ");
			}
			if (log.hasCRC)
				facts.crc.SetToFormat("%08" B_PRIX32, log.crc);
		}
		// the offset only counts when the drive was read directly
		facts.offsetApplied = facts.method != "CD file system" && facts.method != "Substituted";
		facts.offset = job.readOffset;
		facts.disc = job.discID;
		facts.toc = TocText(job);
		{
			BAutolock locker(state.lock);
			facts.drivesAgree = state.logs[work.index].drivesAgree;
		}
		if (facts.drivesAgree > 0)
			facts.check = "Drives agree";
		if (IsLossy(output.format))
			facts.quality = output.quality;
		facts.drive = job.driveName;
		int32 firmware = facts.drive.FindFirst(", firmware");
		if (firmware >= 0)
			facts.drive.Truncate(firmware);
		facts.date = state.startedAt;
		attributes = WriteAttributes(partial, job.album, track, output.format, facts,
			job.extraTags, job.bothNames);
		// a file replaced after a redo or a recovery keeps what the user made of it
		if (job.keepMetadata && BEntry(path.String()).Exists()) {
			if (!CarryOverTags(path, partial)) {
				state.Report(work.index, BString(extension) << ": "
					<< B_TRANSLATE("the old file's tags and cover couldn't be carried over"));
			}
			CarryOverAttributes(path, partial);
		}
		// its contents on disk before it has the name that says it is finished
		SyncFile(partial.String());
		status = BEntry(partial.String()).Rename(path.String(), true);
	}

	if (status != B_CANCELED) {
		BString result("saved and checked");
		if (status != B_OK) {
			result = "FAILED: ";
			result << (errors.IsEmpty() ? strerror(status) : errors.String());
			result.RemoveSet("\r");
			result.ReplaceAll("\n", " ");
		}
		state.Log(work.index, output, result);
	}

	if (status == B_OK) {
		{
			BAutolock locker(state.lock);
			state.ok++;
			state.saved[{ work.index, output.format }] = path;
		}
		if (!attributes) {
			state.Report(work.index, BString(extension) << ": "
				<< B_TRANSLATE("saved, but some attributes couldn't be written"));
		}

		BAutolock folderLocker(state.folderLock);
		// a layout the folder already has is the user's, so it stays
		if (!job.layout.IsEmpty() && !HasLayout(folder)
			&& ApplyLayout(folder, job.layout) != B_OK)
			state.Report(work.index, B_TRANSLATE("the folder layout couldn't be set"));
		if (job.saveCover && !state.cover.IsEmpty()) {
			BString file(folder);
			file << "/" << job.coverName << (state.cover.EndsWith(".png") ? ".png" : ".jpg");
			// with "replace", each track would otherwise copy it again, harmlessly
			if ((job.replace || !BEntry(file.String()).Exists())
				&& CopyAudio(state.cover, file, cancel, [](float) {}) != B_OK)
				state.Report(work.index, B_TRANSLATE("the cover file couldn't be saved"));
		}
	} else {
		BEntry(partial.String()).Remove();
		if (status != B_CANCELED) {
			errors.Trim();
			state.Report(work.index, BString(extension) << ": "
				<< (errors.IsEmpty() ? strerror(status) : errors.String()));
			BAutolock locker(state.lock);
			state.failed++;
			state.problems.insert(work.index);
			work.failed = true;
			work.failedFormats.push_back(output.format);
		}
	}
}


// Each drive keeps its own scratch files, so discs can be ripped at the same time.
static BString
DriveTag(const BString& device)
{
	BString tag(device);
	char* at = tag.LockBuffer(tag.Length());
	for (int32 i = 0; i < tag.Length(); i++) {
		if (!isalnum((unsigned char)at[i]))
			at[i] = '_';
	}
	tag.UnlockBuffer();
	return tag;
}


// the audio of a saved lossless copy, as the CD has it
static bool
DecodeAudio(const BString& path, std::vector<uint8>& audio, const std::atomic<bool>& cancel)
{
	audio.clear();
	const status_t status = RunProcess({ "ffmpeg", "-nostdin", "-v", "error", "-i", path, "-f",
			"s16le", "-ac", "2", "-ar", "44100", "-" },
		[&](const void* data, size_t size) {
			const uint8* bytes = static_cast<const uint8*>(data);
			audio.insert(audio.end(), bytes, bytes + size);
		}, NULL, &cancel);
	return status == B_OK;
}


BString
RetryWorkFolder()
{
	BPath path;
	find_directory(B_USER_CACHE_DIRECTORY, &path);
	path.Append("CDMasher/retry");
	create_directory(path.Path(), 0755);
	return BString(path.Path());
}


bool
PrepareSubstitute(const BString& source, const BString& wavPath, RetryEntry& entry,
	const std::atomic<bool>& cancel)
{
	std::vector<uint8> audio;
	if (!DecodeAudio(source, audio, cancel) || audio.empty() || audio.size() % 4 != 0)
		return false;
	BFile file(wavPath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	uint8 header[44];
	WaveHeader(header, audio.size());
	if (file.InitCheck() != B_OK || file.Write(header, sizeof(header)) != (ssize_t)sizeof(header)
			|| file.Write(audio.data(), audio.size()) != (ssize_t)audio.size())
		return false;
	entry.wav = wavPath;
	entry.length = audio.size();
	entry.hash = kHashStart;
	HashSamples(entry.hash, audio.data(), audio.size());
	uint32 crc = 0xffffffff;
	Crc32Update(crc, audio.data(), audio.size());
	entry.crc = crc ^ 0xffffffff;
	return true;
}


// what each drive read of a damaged track, so another drive's reads can be added to them
static BString
MergeFolder(const BString& discID, int32 trackNumber)
{
	BPath path;
	find_directory(B_USER_CACHE_DIRECTORY, &path);
	path.Append("CDMasher/merge");
	BString name(discID);
	name.ReplaceAll("/", "_");
	path.Append(name.String());
	BString track;
	track << "t" << trackNumber;
	path.Append(track.String());
	return BString(path.Path());
}


static BString
RetryFolder(const BString& device)
{
	BPath path;
	find_directory(B_USER_CACHE_DIRECTORY, &path);
	path.Append("CDMasher/retry");
	if (!device.IsEmpty())
		path.Append(DriveTag(device).String());
	return BString(path.Path());
}


static void
RemoveContents(const char* path)
{
	BDirectory folder(path);
	BEntry entry;
	while (folder.GetNextEntry(&entry) == B_OK) {
		if (entry.IsDirectory()) {
			BPath inner;
			entry.GetPath(&inner);
			RemoveContents(inner.Path());
		}
		entry.Remove();
	}
}


void
ForgetRetainedEncodes(const BString& device)
{
	RemoveContents(RetryFolder(device).String());
}


// Keeps a failed track's audio, and notes what is needed to encode it again.
static void
RetainWork(RipState& state, TrackWork* work)
{
	BString folder = RetryFolder(state.job.device);
	create_directory(folder.String(), 0755);
	BString kept(folder);
	kept << "/track-" << work->index << ".wav";
	if (kept != work->wav && BEntry(work->wav.String()).Rename(kept.String(), true) != B_OK) {
		BEntry(work->wav.String()).Remove();
		return;
	}
	BAutolock locker(state.lock);
	const TrackLog& log = state.logs[work->index];
	for (Format format : work->failedFormats) {
		RetryEntry entry;
		entry.index = work->index;
		entry.format = format;
		entry.wav = kept;
		entry.length = work->length;
		entry.hash = work->hash;
		entry.method = log.method;
		entry.crc = log.hasCRC ? (int64)log.crc : -1;
		entry.arConfidence = log.arConfidence;
		entry.ctdbConfidence = log.ctdbConfidence;
		entry.arMismatch = log.arMismatch;
		entry.uncertain = work->uncertain;
		state.retained.push_back(entry);
	}
}


// Counts an output as dealt with, and finishes the track after its last one.
static void
FinishOutput(RipState& state, TrackWork* work)
{
	bool last;
	bool failed;
	bool uncertain;
	bool repaired;
	int32 arState;
	int32 ctdbState;
	int32 driveAgree;
	int32 left;
	bool hadTrouble;
	{
		BAutolock locker(state.lock);
		hadTrouble = state.troubled.count(work->index) > 0;
		driveAgree = work->driveAgree;
		uncertain = work->uncertain;
		repaired = work->repaired;
		arState = work->arState;
		ctdbState = work->ctdbState;
		left = --work->remaining;
		last = left == 0;
		failed = work->failed;
	}
	if (!state.cancel) {
		if (last) {
			state.Progress(work->index, STAGE_FINISHED, failed ? B_TRANSLATE("Failed")
				: uncertain ? B_TRANSLATE("Uncertain")
				: repaired ? B_TRANSLATE("Repaired ✔")
				: arState == 1 ? B_TRANSLATE("AccurateRip ✔")
				: ctdbState == 1 ? B_TRANSLATE("CTDB ✔")
				: driveAgree > 0 ? (BString(B_TRANSLATE("Drives agree")) << " (" << driveAgree
					<< ")").String()
				: arState == 2 ? B_TRANSLATE("AccurateRip: mismatch")
				: hadTrouble ? B_TRANSLATE("Read with trouble") : B_TRANSLATE("Read cleanly"), 1);
		} else {
			state.Progress(work->index, STAGE_ENCODING, B_TRANSLATE("Encoding"),
				0.6f + 0.4f * (work->outputs - left) / work->outputs);
		}
	}
	if (last) {
		bool keep;
		{
			BAutolock locker(state.lock);
			keep = failed && !state.cancel && !work->failedFormats.empty();
		}
		if (keep)
			RetainWork(state, work);
		else
			BEntry(work->wav.String()).Remove();
		delete work;
		release_sem(state.slots);
	}
}


// Each worker takes the next file to encode from the shared port until the port
// is closed and empty.
// Every rip has a worker for each processor thread, and several rips can run at once, so
// they share this many encodes: with more, every track gets a sliver of a processor, none
// finishes for a long time and they all pile up in memory. This way tracks finish in order.
static sem_id
EncodeSlots()
{
	static sem_id slots = []() {
		system_info info;
		get_system_info(&info);
		return create_sem(std::max((int32)1, (int32)info.cpu_count), "encode slots");
	}();
	return slots;
}


static int32
EncodeWorker(void* data)
{
	RipState& state = *static_cast<RipState*>(data);
	EncodeTask task;
	int32 code;
	while (read_port(state.tasks, &code, &task, sizeof(task)) == (ssize_t)sizeof(task)) {
		const bool haveSlot = acquire_sem(EncodeSlots()) == B_OK;
		bigtime_t start = system_time();
		if (!state.cancel)
			EncodeOutput(state, *task.work, *task.output);
		if (haveSlot)
			release_sem(EncodeSlots());
		{
			BAutolock locker(state.lock);
			state.encodingTime += system_time() - start;
		}
		FinishOutput(state, task.work);
	}
	return 0;
}


// One encoder per processor thread. Encoding is almost entirely processor work,
// and low priority keeps the rest of the system ahead of it.
static int32
WorkerCount(int32 requested)
{
	if (requested > 0)
		return requested;
	system_info info;
	get_system_info(&info);
	return std::max((int32)1, (int32)info.cpu_count);
}


static std::atomic<int32> sRunningJobs(0);


bool
RipInProgress()
{
	return sRunningJobs > 0;
}


// Encodes the raw audio of every track, in order, to one FLAC file with a cue sheet.
static void
FinishImage(RipState& state, const Output& output, const BString& path, ImageBuild& image)
{
	const RipJob& job = state.job;
	const Album& album = job.album;
	image.file.Unset();
	auto giveUp = [&](const BString& why) {
		BEntry(image.raw.String()).Remove();
		state.imageNote = BString("FAILED: ") << why;
		state.Report(-1, BString(B_TRANSLATE("The whole-disc image: ")) << why);
		BAutolock locker(state.lock);
		state.failed++;
	};
	if (!image.ok || image.tracks != (int32)album.tracks.size()) {
		giveUp(B_TRANSLATE("a track couldn't be read, so the image is incomplete."));
		return;
	}
	// the audio must be as long as the disc's table of contents says
	const Track& last = album.tracks.back();
	const int64 expected = (int64)(last.startFrame + last.frames - album.tracks.front().startFrame)
		* kCDFrameSize;
	BString lengthNote;
	if (image.length != expected) {
		lengthNote.SetToFormat("note: the image holds %" B_PRId64 " sectors but the table of "
			"contents implies %" B_PRId64 "\n", image.length / kCDFrameSize,
			expected / kCDFrameSize);
	}

	BString folder(path);
	folder.Truncate(folder.FindLast('/'));
	BString working = WorkingFolder(job, output);
	BString partial(working);
	partial << "/image.flac";
	status_t status = create_directory(folder.String(), 0755);
	if (status == B_OK)
		status = create_directory(working.String(), 0755);
	BString errors;
	if (status == B_OK) {
		std::vector<BString> arguments = { "flac", "--silent", "--force", "--verify", "--best",
			"--no-utf8-convert", "--force-raw-format", "--endian=little", "--sign=signed",
			"--channels=2", "--bps=16", "--sample-rate=44100" };
		auto tag = [&](const char* name, const BString& value) {
			if (!value.IsEmpty())
				arguments.insert(arguments.end(), { "-T", BString(name) << "=" << value });
		};
		tag("ALBUM", album.title);
		tag("ARTIST", album.artist);
		tag("ALBUMARTIST", album.artist);
		tag("DATE", album.year);
		tag("GENRE", album.genre);
		tag("DISCNUMBER", BString() << album.disc);
		tag("DISCTOTAL", BString() << album.discCount);
		tag("MUSICBRAINZ_ALBUMID", album.releaseID);
		tag("MUSICBRAINZ_RELEASEGROUPID", album.releaseGroupID);
		tag("COMMENT", "Whole-disc image; the tracks are in the .cue sheet");
		if (!state.losslessCover.IsEmpty())
			arguments.push_back(BString("--picture=") << state.losslessCover);
		arguments.insert(arguments.end(), { "-o", partial, image.raw });
		status = RunProcess(arguments, nullptr, &errors, &state.cancel);
	}
	int64 length = 0;
	uint64 hash = 0;
	if (status == B_OK)
		status = Decode(partial, length, hash, state.cancel);
	if (status == B_OK && (length != image.length || hash != image.hash)) {
		status = B_BAD_DATA;
		errors = B_TRANSLATE("the audio doesn't match what was read");
	}
	BEntry(image.raw.String()).Remove();
	if (status == B_CANCELED) {
		BEntry(partial.String()).Remove();
		return;
	}
	if (status == B_OK) {
		SyncFile(partial.String());
		status = BEntry(partial.String()).Rename(path.String(), true);
	}
	if (status != B_OK) {
		BEntry(partial.String()).Remove();
		errors.Trim();
		giveUp(errors.IsEmpty() ? BString(strerror(status)) : errors);
		return;
	}

	BString cue(path);
	cue.Truncate(cue.FindLast('.'));
	cue << ".cue";
	BString name(path.String() + path.FindLast('/') + 1);
	const bool cued = WriteImageCueSheet(album, cue, name);
	// the whole disc's CRC-32, the number CTDB and others compare
	BString crc;
	crc.SetToFormat("%08" B_PRIX32, ~image.crc);
	state.imagePath = path;
	state.imageNote.SetToFormat("%s\nsaved and checked (%" B_PRId64 " sectors, CRC-32 of the "
		"audio %s)\n%s%s", path.String(), image.length / kCDFrameSize, crc.String(),
		lengthNote.String(), cued ? "" : "FAILED: the cue sheet couldn't be saved\n");
	if (!cued)
		state.Report(-1, B_TRANSLATE("The image's cue sheet couldn't be saved."));
	BAutolock locker(state.lock);
	state.ok++;
	// folders left empty by this output are removed with the others
}


// ---- repairing with the CUETools Database's recovery data ----

struct RepairRegion {
	int64	startSample = 0;	// from the first audio track
	int64	samples = 0;
	int32	number = -1;		// the track's place in the database's list, or -1
	int64	imageOffset = -1;	// bytes into the whole-disc image's audio, or -1
};


struct DeferredTrack {
	TrackWork*					work;
	std::vector<const Output*>	outputs;
};


// Feeds a track's audio to the repair engine.
static void
FeedRepair(RepairEngine& engine, const BString& wav, int64 startSample)
{
	BFile in(wav.String(), B_READ_ONLY);
	if (in.InitCheck() != B_OK || in.Seek(kWaveHeader, SEEK_SET) != kWaveHeader)
		return;
	std::vector<int16> buffer(64 * 1024 * 2);
	int64 done = 0;
	ssize_t bytes;
	while ((bytes = in.Read(buffer.data(), buffer.size() * sizeof(int16))) > 0) {
		const int64 samples = bytes / 4;
		engine.AddSamples(startSample + done, buffer.data(), samples);
		done += samples;
	}
}


static BString
PositionText(int64 sector)
{
	BString text;
	text.SetToFormat("%d:%02d.%02d", (int)(sector / 75 / 60), (int)(sector / 75 % 60),
		(int)(sector % 75));
	return text;
}


// Tries to mend the tracks that didn't verify. Returns true if any were repaired; if not,
// why says why.
static bool
RepairDisc(RipState& state, const CTDBDisc& ctdb, const RepairEngine& engine, int32 stride,
	int32 npar, const std::vector<RepairRegion>& regions,
	const std::vector<DeferredTrack>& deferred, ImageBuild* image, BString& why)
{
	std::vector<const CTDBEntry*> candidates;
	for (const CTDBEntry& entry : ctdb.entries) {
		if (!entry.parityURL.IsEmpty() && entry.toc == ctdb.toc && entry.npar == npar
				&& entry.stride * 2 == stride)
			candidates.push_back(&entry);
	}
	if (candidates.empty()) {
		why = B_TRANSLATE("the database has no recovery data for this disc.");
		return false;
	}
	std::sort(candidates.begin(), candidates.end(),
		[](const CTDBEntry* a, const CTDBEntry* b) { return a->confidence > b->confidence; });

	// the entry must be shown to line up with our audio: one of our tracks matches it
	const CTDBEntry* chosen = NULL;
	bool tooFew = false;
	for (const CTDBEntry* entry : candidates) {
		int32 aligned = 0;
		bool arVerified;
		{
			BAutolock locker(state.lock);
			arVerified = state.arVerified > 0;
			for (size_t t = 0; t < regions.size(); t++) {
				const int32 number = regions[t].number;
				if (number >= 0 && number < (int32)entry->trackCRCs.size()
						&& state.logs[t].hasCRC && state.logs[t].crc == entry->trackCRCs[number])
					aligned++;
			}
		}
		if (aligned == 0)
			continue;
		if (entry->confidence < 2 && !arVerified) {
			tooFew = true;
			continue;
		}
		chosen = entry;
		break;
	}
	if (chosen == NULL) {
		why = tooFew ? B_TRANSLATE("the only matching recovery data comes from a single rip, "
				"which isn't trustworthy enough.")
			: B_TRANSLATE("no track of this rip matches a database entry that has recovery "
				"data, so the audio can't be shown to line up with it.");
		return false;
	}

	std::vector<uint16> syndromes;
	if (FetchCTDBParity(*chosen, syndromes) != B_OK) {
		why = B_TRANSLATE("the recovery data couldn't be downloaded.");
		return false;
	}
	std::vector<RepairEngine::Fix> fixes;
	int32 badParts = 0;
	const int result = engine.Decode(syndromes, fixes, badParts);
	if (result < 0) {
		why = B_TRANSLATE("the damage is more than the recovery data can mend.");
		return false;
	}
	if (result == 0 || fixes.empty()) {
		why = B_TRANSLATE("the recovery data found nothing to correct.");
		return false;
	}

	// which track each fix belongs to
	std::map<int32, std::vector<RepairEngine::Fix>> byTrack;
	std::map<int32, std::set<int64>> sectors;
	for (const RepairEngine::Fix& fix : fixes) {
		const int64 sample = fix.index / 2;
		int32 found = -1;
		for (size_t t = 0; t < regions.size(); t++) {
			if (regions[t].number >= 0 && sample >= regions[t].startSample
					&& sample < regions[t].startSample + regions[t].samples)
				found = (int32)t;
		}
		if (found < 0) {
			why = B_TRANSLATE("the damage lies outside the tracks.");
			return false;
		}
		byTrack[found].push_back(fix);
		sectors[found].insert(sample / 588);
	}

	struct Source {
		BString path;
		off_t offset = 0;
	};
	// where a track's audio is kept: its own file if it waited, else the image
	auto sourcesOf = [&](int32 t) {
		std::vector<Source> list;
		for (const DeferredTrack& d : deferred) {
			if (d.work->index == t)
				list.push_back({ d.work->wav, kWaveHeader });
		}
		if (image != NULL && image->ok && regions[t].imageOffset >= 0)
			list.push_back({ image->raw, (off_t)regions[t].imageOffset });
		return list;
	};
	auto mended = [&](int32 t, std::vector<uint8>& data) {
		const std::vector<Source> list = sourcesOf(t);
		if (list.empty())
			return false;
		data.resize((size_t)regions[t].samples * 4);
		BFile file(list[0].path.String(), B_READ_ONLY);
		if (file.InitCheck() != B_OK
				|| file.ReadAt(list[0].offset, data.data(), data.size()) != (ssize_t)data.size())
			return false;
		for (const RepairEngine::Fix& fix : byTrack[t]) {
			const int64 at = (fix.index - regions[t].startSample * 2) * 2;
			data[at] ^= fix.xorWith & 0xff;
			data[at + 1] ^= fix.xorWith >> 8;
		}
		return true;
	};
	auto crcOf = [](const std::vector<uint8>& data) {
		uint32 crc = 0xffffffff;
		Crc32Update(crc, data.data(), data.size());
		return crc ^ 0xffffffff;
	};

	// first only look: nothing is written unless every corrected track matches
	std::vector<uint8> data;
	for (const auto& entry : byTrack) {
		const int32 t = entry.first;
		{
			BAutolock locker(state.lock);
			if (state.verifiedTracks.count(t) != 0) {
				why = B_TRANSLATE("the recovery data wants to change a track that already "
					"verified, so it was not used.");
				return false;
			}
		}
		if (!mended(t, data)) {
			why = B_TRANSLATE("a track's audio wasn't available to correct.");
			return false;
		}
		if (crcOf(data) != chosen->trackCRCs[regions[t].number]) {
			why = B_TRANSLATE("the corrected audio still didn't match the database, so "
				"nothing was changed.");
			return false;
		}
	}

	// now write
	bool imageChanged = false;
	for (const auto& entry : byTrack) {
		const int32 t = entry.first;
		if (!mended(t, data)) {
			why = B_TRANSLATE("a corrected track couldn't be saved.");
			return false;
		}
		for (const Source& source : sourcesOf(t)) {
			BFile file(source.path.String(), B_READ_WRITE);
			if (file.InitCheck() != B_OK
					|| file.WriteAt(source.offset, data.data(), data.size())
						!= (ssize_t)data.size()) {
				why = B_TRANSLATE("a corrected track couldn't be saved.");
				return false;
			}
			if (image != NULL && source.path == image->raw)
				imageChanged = true;
		}
		const uint32 crc = crcOf(data);
		BString positions;
		int32 shown = 0;
		for (int64 sector : sectors[t]) {
			if (shown++ == 4) {
				positions << ", ...";
				break;
			}
			positions << (shown > 1 ? ", " : "") << PositionText(sector);
		}
		BString report;
		report.SetToFormat(B_TRANSLATE("repaired %d damaged sectors (at %s of the disc) with "
			"the CTDB recovery data. The audio now matches the database (confidence %d)."),
			(int)sectors[t].size(), positions.String(), (int)chosen->confidence);
		state.Report(t, report);
		BAutolock locker(state.lock);
		TrackLog& log = state.logs[t];
		log.crc = crc;
		log.hasCRC = true;
		log.ctdbConfidence = chosen->confidence;
		log.repairedSectors = (int32)sectors[t].size();
		log.arMismatch = false;
		log.ctdb.SetToFormat("matches (confidence %d) after repair of %d damaged sectors",
			(int)chosen->confidence, (int)sectors[t].size());
		state.verifiedTracks.insert(t);
		state.arMismatches.erase(t);
		state.troubled.erase(t);
		state.problems.erase(t);
		state.ctdbVerified++;
		if (state.ctdbVerified == 1 || chosen->confidence < state.ctdbLowest)
			state.ctdbLowest = chosen->confidence;
		state.repairedTracks++;
		state.repairedSectors += (int32)sectors[t].size();
		for (const DeferredTrack& d : deferred) {
			if (d.work->index != t)
				continue;
			d.work->hash = kHashStart;
			HashSamples(d.work->hash, data.data(), data.size());
			d.work->repaired = true;
			d.work->ctdbState = 1;
			if (d.work->arState == 2)
				d.work->arState = 0;
			if (d.work->uncertain) {
				d.work->uncertain = false;
				state.uncertain--;
			}
		}
	}
	if (imageChanged && image != NULL) {
		// the image's checksums were made before the repair
		image->hash = kHashStart;
		image->crc = 0xffffffff;
		BFile in(image->raw.String(), B_READ_ONLY);
		std::vector<uint8> buffer(256 * 1024);
		ssize_t bytes;
		while ((bytes = in.Read(buffer.data(), buffer.size())) > 0) {
			HashSamples(image->hash, buffer.data(), bytes);
			Crc32Update(image->crc, buffer.data(), bytes);
		}
	}
	return true;
}


void
RunRipJob(const RipJob& job, const BMessenger& target, const std::atomic<bool>& cancel)
{
	bigtime_t started = system_time();
	const time_t startedAt = time(NULL);
	struct Running {
		Running() { sRunningJobs++; }
		~Running() { sRunningJobs--; }
	} running;

	// told to start now, then warmed up just before the first track is read
	if (!job.device.IsEmpty())
		StartDriveMotor(job.device.String());
	// the speed this drive was calibrated to, put back as it was when the rip is over
	struct SpeedGuard {
		BString device;
		bool set = false;
		~SpeedGuard()
		{
			if (set)
				SetReadSpeed(device.String(), 0);
		}
	} speedGuard;
	if (job.readSpeed > 0 && !job.device.IsEmpty()) {
		speedGuard.device = job.device;
		speedGuard.set = SetReadSpeed(job.device.String(), job.readSpeed) == B_OK;
	}

	BPath work;
	find_directory(B_USER_CACHE_DIRECTORY, &work);
	work.Append("CDMasher/work");
	if (!job.device.IsEmpty())
		work.Append(DriveTag(job.device).String());
	create_directory(work.Path(), 0755);

	if (job.retry.empty())
		ForgetRetainedEncodes(job.device);
	RipState state(job, target, cancel);
	state.startedAt = startedAt;
	state.cover = PrepareCover(job.coverPath, 0, work.Path(), "cover", cancel,
		job.coverQuality, 0);
	// the most each group's formats can hold; the chosen limit only applies to lossy files
	auto limitFor = [&](bool lossy) {
		off_t most = kMaxCoverSize;
		for (const Output& output : job.outputs) {
			if (output.format != FORMAT_IMAGE && IsLossy(output.format) == lossy
					&& (output.format == FORMAT_VORBIS || output.format == FORMAT_OPUS))
				most = std::min(most, kMaxOggCoverSize);
		}
		if (lossy && job.coverMaxKB > 0)
			most = std::min(most, (off_t)job.coverMaxKB * 1024);
		return most;
	};
	auto sized = [&](int32 edge, const char* name, bool lossy) {
		if (edge < 0)
			return BString();
		const off_t most = limitFor(lossy);
		return edge == 0 && most >= kMaxCoverSize ? state.cover
			: PrepareCover(job.coverPath, edge, work.Path(), name, cancel,
				job.coverQuality, most);
	};
	state.mp3Cover = sized(job.mp3CoverEdge, "cover-mp3", true);
	state.losslessCover = sized(job.losslessCoverEdge, "cover-lossless", false);
	// the whole-disc image: every track is read for it, chosen or not
	const Output* imageOutput = NULL;
	for (const Output& output : job.outputs) {
		if (output.format == FORMAT_IMAGE)
			imageOutput = &output;
	}
	bool imageWanted = imageOutput != NULL && job.retry.empty();
	BString imagePath;
	ImageBuild image;
	if (imageWanted) {
		imagePath = ImagePath(job.album, *imageOutput);
		if (!job.replace && BEntry(imagePath.String()).Exists()) {
			imageWanted = false;
			state.discReport << B_TRANSLATE("The whole-disc image already exists, so it was "
				"kept.") << "\n";
			state.imageNote = BString(imagePath) << "\nkept the existing file, not checked";
		} else {
			image.raw << work.Path() << "/image.pcm";
			image.file.SetTo(image.raw.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
			if (image.file.InitCheck() != B_OK) {
				imageWanted = false;
				state.discReport << B_TRANSLATE("The whole-disc image couldn't be started.")
					<< "\n";
				state.imageNote = "FAILED: couldn't make the temporary file";
				state.failed++;
			}
		}
	}
	for (const Track& track : job.album.tracks)
		state.total += track.selected || imageWanted ? 1 : 0;

	int32 workerCount = WorkerCount(job.workers);
	// enough tracks in flight to keep every worker supplied; the port holds all
	// their files, so only the semaphore ever holds the reader back
	// one more than the workers, so reading overlaps even with a single one
	int32 trackLimit = workerCount + 1;
	state.slots = create_sem(trackLimit, "rip slots");
	state.tasks = create_port(trackLimit * std::max((size_t)1, job.outputs.size()),
		"rip encodes");

	// Encoders, and the tools they run, get low priority so the desktop, audio
	// playback and the disc reader stay responsive however busy they are.
	std::vector<thread_id> workers;
	for (int32 i = 0; i < workerCount && state.slots >= 0 && state.tasks >= 0; i++) {
		BString name;
		name << "ripper: encoder " << i + 1;
		thread_id worker = spawn_thread(EncodeWorker, name, B_LOW_PRIORITY, &state);
		if (worker >= 0 && resume_thread(worker) == B_OK)
			workers.push_back(worker);
	}

	bigtime_t readingTime = 0;
	bool firstRead = true;	// the drive has only just been told to start
	bigtime_t lastReadEnd = 0;
	bool warmedUp = false;
	// what other people's rips of this disc looked like, to check ours against
	ARDisc accurateRip;
	if (job.checkAccurateRip && !job.toc.empty() && !cancel) {
		status_t asked = FetchAccurateRip(job.toc, job.firstTrack, job.cddbID, accurateRip);
		state.arState = asked != B_OK ? 2 : accurateRip.found ? 3 : 1;
	}
	CTDBDisc ctdb;
	if (job.checkCTDB && !job.toc.empty() && !cancel) {
		status_t asked = FetchCTDB(job.toc, job.firstTrack, ctdb);
		state.ctdbState = asked != B_OK ? 2 : ctdb.found ? 3 : 1;
	}
	const int32 discTracks = AccurateRipTrackCount(job.toc, job.firstTrack);

	// repairing damaged tracks needs every track's audio, in one session
	std::unique_ptr<RepairEngine> repairEngine;
	std::vector<RepairRegion> regions(job.album.tracks.size());
	std::vector<DeferredTrack> deferred;
	int32 repairStride = 0, repairNpar = 0, repairNeeded = 0, repairFed = 0;
	if (job.repairCTDB && job.checkCTDB && job.retry.empty() && ctdb.found && !cancel
			&& !job.toc.empty()) {
		const CTDBEntry* first = NULL;
		for (const CTDBEntry& entry : ctdb.entries) {
			if (!entry.parityURL.IsEmpty() && entry.toc == ctdb.toc && entry.npar >= 2
					&& entry.stride > 0) {
				first = &entry;
				break;
			}
		}
		bool usable = first != NULL;
		int64 originFrame = -1, nextFrame = 0, imageBytes = 0;
		int64 audioFrames = 0;
		for (size_t i = 0; i < job.album.tracks.size() && usable; i++) {
			const Track& track = job.album.tracks[i];
			const int32 number = track.number - job.firstTrack;
			if (imageWanted)
				regions[i].imageOffset = imageBytes;
			imageBytes += (int64)track.frames * kCDFrameSize;
			if (track.number < job.firstTrack || number < 0 || number >= discTracks)
				continue;
			if (!track.selected && !imageWanted)
				usable = false;
			if (originFrame < 0)
				originFrame = track.startFrame;
			else if (track.startFrame != nextFrame)
				usable = false;
			nextFrame = track.startFrame + track.frames;
			regions[i].number = number;
			regions[i].startSample = (int64)(track.startFrame - originFrame) * 588;
			regions[i].samples = (int64)track.frames * 588;
			audioFrames += track.frames;
			repairNeeded++;
		}
		if (usable && originFrame >= 0 && job.toc[0] > job.toc[job.firstTrack]
				&& audioFrames == (int64)job.toc[0] - job.toc[job.firstTrack]) {
			repairStride = first->stride * 2;
			repairNpar = first->npar;
			repairEngine.reset(new RepairEngine(audioFrames * 588, repairStride, repairNpar));
			if (!repairEngine->Valid())
				repairEngine.reset();
		}
	}
	// tracks in a row that no read command could be answered for: the drive is gone, and the
	// rest of the disc would only repeat it
	int32 deadReads = 0;
	for (size_t i = 0; i < job.album.tracks.size() && !cancel && !workers.empty(); i++) {
		if (deadReads >= 2) {
			state.Report(-1, B_TRANSLATE("The drive has stopped answering, so the rest of the "
				"disc was not tried. Restart the computer, then redo the tracks that are "
				"missing."));
			break;
		}
		const Track& track = job.album.tracks[i];
		const bool inImage = imageWanted;
		if (!track.selected && !inImage)
			continue;

		if (!job.retry.empty()) {
			// encoding again from the audio kept the first time
			std::vector<const Output*> again;
			const RetryEntry* kept = NULL;
			for (const RetryEntry& entry : job.retry) {
				if (entry.index != (int32)i)
					continue;
				kept = &entry;
				for (const Output& output : job.outputs) {
					if (output.format == entry.format)
						again.push_back(&output);
				}
			}
			if (kept == NULL || again.empty())
				continue;
			if (!BEntry(kept->wav.String()).Exists()) {
				state.Report(i, B_TRANSLATE("the audio kept for another try is gone."));
				state.Progress(i, STAGE_FINISHED, B_TRANSLATE("Failed"), 1);
				BAutolock locker(state.lock);
				state.failed += again.size();
				continue;
			}
			status_t slot;
			do {
				slot = acquire_sem_etc(state.slots, 1, B_RELATIVE_TIMEOUT, 200000);
			} while ((slot == B_TIMED_OUT || slot == B_INTERRUPTED) && !cancel);
			if (slot != B_OK)
				break;
			TrackWork* pending = new TrackWork;
			pending->index = i;
			pending->wav = kept->wav;
			pending->length = kept->length;
			pending->hash = kept->hash;
			pending->uncertain = kept->uncertain;
			pending->arState = kept->arMismatch ? 2 : kept->arConfidence >= 0 ? 1 : 0;
			pending->outputs = pending->remaining = again.size();
			{
				BAutolock locker(state.lock);
				TrackLog& log = state.logs[i];
				log.method = kept->method;
				log.hasCRC = kept->crc >= 0;
				log.crc = (uint32)kept->crc;
				log.arConfidence = kept->arConfidence;
				log.ctdbConfidence = kept->ctdbConfidence;
				log.arMismatch = kept->arMismatch;
				log.accurate = "kept from the first attempt";
			}
			state.Progress(i, STAGE_WAITING, B_TRANSLATE("Waiting: encode"), 0.6f);
			for (const Output* output : again) {
				EncodeTask task = { pending, output };
				if (write_port(state.tasks, 0, &task, sizeof(task)) != B_OK) {
					{
						BAutolock locker(state.lock);
						state.failed++;
						state.problems.insert(i);
						pending->failed = true;
					}
					FinishOutput(state, pending);
				}
			}
			continue;
		}

		std::vector<const Output*> wanted;
		int32 existing = 0;
		for (const Output& output : job.outputs) {
			if (output.format == FORMAT_IMAGE || !track.selected)
				continue;
			if (!job.replace && BEntry(OutputPath(job.album, track, output).String()).Exists()) {
				existing++;
				{
					BAutolock locker(state.lock);
					state.kept[{ i, output.format }] = OutputPath(job.album, track, output);
				}
				state.Log(i, output, "kept the existing file, not checked", false);
			} else
				wanted.push_back(&output);
		}
		{
			BAutolock locker(state.lock);
			state.skipped += existing;
		}
		const bool readOnly = wanted.empty();	// read only for the image
		if (readOnly && !inImage) {
			state.Progress(i, STAGE_FINISHED, B_TRANSLATE("Skipped"), 1);
			continue;
		}

		// wait here while enough tracks are already waiting to be encoded
		const bigtime_t waitStart = system_time();
		status_t slot;
		do {
			slot = acquire_sem_etc(state.slots, 1, B_RELATIVE_TIMEOUT, 200000);
		} while ((slot == B_TIMED_OUT || slot == B_INTERRUPTED) && !cancel);
		if (slot != B_OK)
			break;
		const double waited = (system_time() - waitStart) / 1e6;

		TrackWork* pending = new TrackWork;
		pending->index = i;
		pending->wav << work.Path() << "/track-" << (int32)i << ".wav";
		pending->outputs = pending->remaining = wanted.size();

		if (job.warmUp && !warmedUp && !job.device.IsEmpty() && track.startFrame > 0) {
			// right before the first track, so the drive doesn't go idle again
			warmedUp = true;
			state.Progress(i, STAGE_READING, B_TRANSLATE("Starting the drive"), 0);
			int32 audioStart, audioEnd;
			AudioRange(job.album.tracks, audioStart, audioEnd);
			WarmUpDrive(job.device, std::max(track.startFrame, audioStart), audioEnd, 40,
				30000000, cancel);
		}
		state.Progress(i, STAGE_READING, B_TRANSLATE("Reading"), 0);
		bigtime_t readStart = system_time();
		bigtime_t lastUpdate = 0;
		const bool hidden = track.number == 0;
		off_t trackSize = 0;
		if (hidden)
			trackSize = kWaveHeader + (off_t)track.frames * kCDFrameSize;
		else
			BEntry(track.path.String()).GetSize(&trackSize);
		bigtime_t liveStart = readStart, spanStart = readStart;
		float livePart = 0, spanPart = 0;
		// how much of the track one unit of progress is: careful reading spreads the track
		// over its stages, so the rate has to be scaled back to the audio actually read
		float readShare = 1;
		// careful reading delivers sectors in bursts: a longer window shows the real pace
		const bigtime_t liveSpan = job.careful ? 4 * kLiveSpan : kLiveSpan;
		BString reading(B_TRANSLATE("Reading"));
		bool changed = false;
		auto progress = [&](float part) {
			bigtime_t now = system_time();
			if (now - liveStart >= liveSpan) {
				state.ReadRate((double)(part - livePart) / readShare * trackSize * 1000000
					/ (now - liveStart), false);
				liveStart = now;
				livePart = part;
			}
			if (now - spanStart >= kSpeedSpan) {
				state.ReadRate((double)(part - spanPart) / readShare * trackSize * 1000000
					/ (now - spanStart), true);
				spanStart = now;
				spanPart = part;
			}
			if (changed || now - lastUpdate > 250000) {
				lastUpdate = now;
				changed = false;
				state.Progress(i, STAGE_READING, reading, part * 0.6f);
			}
		};

		status_t status = B_ERROR;
		bool silent = true;
		auto take = [&](const void* data, size_t size) {
			HashSamples(pending->hash, data, size);
			const uint8* bytes = static_cast<const uint8*>(data);
			silent = silent && std::all_of(bytes, bytes + size,
				[](uint8 byte) { return byte == 0; });
		};
		BString recoveredHow;
		if (job.recover && !hidden && !job.device.IsEmpty() && track.startFrame > 0) {
			// reads it again and again, and lets AccurateRip choose between the readings
			std::set<uint32> targets;
			const int32 index = track.number - job.firstTrack;
			if (accurateRip.found && index >= 0 && index < discTracks) {
				for (const ARSubmission& submission : accurateRip.tracks[index])
					targets.insert(submission.crc);
			}
			// CTDB's CRC-32 of a middle track is a plain one, so it can choose too
			std::set<uint32> crcTargets;
			bool databaseKnowsTrack = false;
			if (ctdb.found && index >= 0 && index < discTracks) {
				for (const CTDBEntry& entry : ctdb.entries)
					databaseKnowsTrack = databaseKnowsTrack || index < (int32)entry.trackCRCs.size();
			}
			if (ctdb.found && index > 0 && index < discTracks - 1) {
				for (const CTDBEntry& entry : ctdb.entries) {
					if (index < (int32)entry.trackCRCs.size())
						crcTargets.insert(entry.trackCRCs[index]);
				}
			}
			int32 audioStart, audioEnd;
			AudioRange(job.album.tracks, audioStart, audioEnd);
			RecoverResult recovered;
			const int32 blocks = (trackSize - kWaveHeader) / kCDFrameSize;
			// what the drives that read this track before saw
			const BString mergeDir = MergeFolder(job.discID, track.number);
			std::vector<AlignedPool> others;
			// by the drive, not the port: a drive moved to another port is still the same one
			BString driveKey(job.driveName);
			const int32 comma = driveKey.FindFirst(", firmware");
			if (comma > 0)
				driveKey.Truncate(comma);
			const BString myTag = DriveTag(driveKey.IsEmpty() ? job.device : driveKey);
			{
				BDirectory dir(mergeDir.String());
				BEntry entry;
				while (dir.GetNextEntry(&entry) == B_OK) {
					char name[B_FILE_NAME_LENGTH];
					entry.GetName(name);
					BString fileName(name);
					if (!fileName.EndsWith(".pool") || fileName == BString(myTag) << ".pool")
						continue;
					BPath path;
					entry.GetPath(&path);
					AlignedPool pool;
					if (LoadAlignedPool(path.Path(), blocks, pool))
						others.push_back(pool);
				}
			}
			// and what an earlier try left on record, with the saved copy standing for the rest
			TrackRecord record;
			// a record's reads count as one pool, but each drive that made them is one more drive
			int32 recordDrives = 0;
			const bool haveRecord = !job.discID.IsEmpty()
				&& LoadRecord(job.discID, track.number, record);
			if (haveRecord && record.state.Valid()) {
				std::vector<uint8> audio;
				AlignedPool pool;
				bool used = false;
				for (const auto& saved : record.files) {
					BEntry entry(saved.second.String());
					if ((saved.first == "FLAC" || saved.first == "ALAC") && entry.Exists()
							&& DecodeAudio(saved.second, audio, cancel)
							&& PoolFromRecord(record, audio, pool)) {
						others.push_back(pool);
						used = true;
						BString mine(job.driveName);
						const int32 comma = mine.FindFirst(", firmware");
						if (comma >= 0)
							mine.Truncate(comma);
						for (const BString& drive : record.drives)
							recordDrives += drive != mine ? 1 : 0;
						break;
					}
				}
				if (!used) {
					state.Report(i, B_TRANSLATE("what earlier tries found can't be used: the "
						"saved copy of this track is gone or has changed."), true);
				}
			}
			status = RecoverTrack(job.device, track.startFrame, blocks, job.readOffset,
				audioStart, audioEnd, index == 0, index == discTracks - 1, targets, crcTargets, others,
				job.readSpeed, pending->wav, cancel,
				[&](float part, int what, int left, int round) {
					BString label;
					if (what == 0) {
						label.SetToFormat(B_TRANSLATE("Rereading, pass %d of %d"), left,
							(int)kRecoverFullPasses);
					} else {
						label.SetToFormat(B_TRANSLATE("Rereading doubtful sectors (%d left), "
							"round %d of %d"), left, round, (int)kRecoverMostRounds);
					}
					// the pool from the record is not a drive of its own
					const int32 otherDrives = (int32)others.size() - (recordDrives > 0 ? 1 : 0)
						+ recordDrives;
					if (otherDrives > 0) {
						BString combined;
						combined.SetToFormat(otherDrives == 1
							? B_TRANSLATE(", with 1 other drive's reads")
							: B_TRANSLATE(", with %d other drives' reads"), (int)otherDrives);
						label << combined;
					}
					if (reading != label) {
						reading = label;
						changed = true;
					}
					progress(part);
				}, take, recovered);
			if (recovered.failedFrames > 0) {
				BString facts;
				std::vector<std::pair<BString, BString> > fields;
				fields.push_back({ BString("drive"), job.driveName });
				fields.push_back({ BString("track"), BString() << (int32)track.number });
				facts.SetToFormat("%d", (int)recovered.failedFrames);
				fields.push_back({ BString("failed frames, first pass"), facts });
				facts.SetToFormat("%.1f", recovered.errorSeconds / recovered.failedFrames);
				fields.push_back({ BString("seconds to fail each"), facts });
				LogDriveEvent("error handling (recover)", fields);
			}
			BString note;
			int32 agreeCount = 0;	// drives that read every sector alike, when nothing else vouches
			if (status == B_OK && recovered.matched) {
				// nothing left to combine
				RemoveContents(mergeDir.String());
				BEntry(mergeDir.String()).Remove();
				if (!job.discID.IsEmpty())
					RemoveRecord(job.discID, track.number);
			} else if (status == B_OK && !job.discID.IsEmpty()) {
				TrackRecord kept = haveRecord ? record : TrackRecord();
				kept.discID = job.discID;
				kept.album = BString(job.album.artist) << " - " << job.album.title;
				kept.title = track.title;
				kept.trackNumber = track.number;
				kept.firstTrack = job.firstTrack;
				kept.toc = TrimToc(job.toc, job.firstTrack);
				kept.firstOnDisc = index == 0;
				kept.lastOnDisc = index == discTracks - 1;
				if (kept.created == 0)
					kept.created = time(NULL);
				kept.updated = time(NULL);
				if (std::find(kept.drives.begin(), kept.drives.end(), driveKey)
						== kept.drives.end() && !driveKey.IsEmpty())
					kept.drives.push_back(driveKey);
				kept.files.clear();
				for (const Output* output : wanted) {
					kept.files.push_back({ BString(FormatName(output->format)),
						OutputPath(job.album, track, *output) });
				}
				kept.state = recovered.state;
				if (SaveRecord(kept)) {
					// the older whole-track files are folded into the record
					RemoveContents(mergeDir.String());
					BEntry(mergeDir.String()).Remove();
				}
				recovered.drives = std::max<int32>(recovered.drives, (int32)kept.drives.size());
				// several drives of more than one make reading every sector the same is evidence
				// of its own, where no database can say
				std::set<BString> makers;
				for (const BString& drive : kept.drives)
					makers.insert(MakerOf(drive));
				if (kept.drives.size() >= kDrivesToAgree && makers.size() >= 2
						&& recovered.disputed == 0 && recovered.unread == 0)
					agreeCount = kept.drives.size();
				BAutolock locker(state.lock);
				state.mergeDrives = std::max(state.mergeDrives, recovered.drives);
			}
			if (status == B_OK && recovered.matched && recovered.decidedBy != 0) {
				// no vote was needed: one drive's readings agreed with a database alone
				note.SetToFormat(recovered.decidedBy == 1
					? B_TRANSLATE("verified on this drive's own readings (%d full reads), "
						"without needing the other drives' votes.")
					: B_TRANSLATE("verified on another drive's saved readings, which agreed "
						"with a database by themselves, without a vote (%d full reads here)."),
					(int)recovered.passes);
				recoveredHow = "recovered by rereading, matched AccurateRip";
				state.Report(i, note, true);
			} else if (status == B_OK && recovered.matched) {
				note.SetToFormat(B_TRANSLATE("recovered: %d full reads and %d rereads of the "
					"sectors the reads disagreed on, then the combination that matches "
					"AccurateRip (%lld tried; %d drives' reads)."), (int)recovered.passes,
					(int)recovered.rereads, (long long)recovered.combinations,
					(int)recovered.drives);
				recoveredHow = "recovered by rereading, matched AccurateRip";
				state.Report(i, note, true);
			} else if (status == B_OK && agreeCount > 0 && !databaseKnowsTrack) {
				note.SetToFormat(B_TRANSLATE("%d drives of different makes read every sector "
					"alike, so the track counts as verified across them."), (int)agreeCount);
				recoveredHow = "recovered by rereading, drives agree";
				state.Report(i, note, true);
				BAutolock locker(state.lock);
				pending->driveAgree = agreeCount;
				state.logs[i].drivesAgree = agreeCount;
				state.troubled.erase(i);
				state.problems.erase(i);
			} else if (status == B_OK) {
				// the stretches still in doubt, as times in the track
				BString places;
				int32 shown = 0;
				for (size_t k = 0; k < recovered.doubtFrames.size() && shown < 3;) {
					size_t end = k;
					while (end + 1 < recovered.doubtFrames.size()
							&& recovered.doubtFrames[end + 1] - recovered.doubtFrames[end] <= 75)
						end++;
					const int32 from = recovered.doubtFrames[k] / 75;
					const int32 to = recovered.doubtFrames[end] / 75;
					BString one;
					if (to > from) {
						one.SetToFormat("%d:%02d-%d:%02d", (int)(from / 60), (int)(from % 60),
							(int)(to / 60), (int)(to % 60));
					} else
						one.SetToFormat("%d:%02d", (int)(from / 60), (int)(from % 60));
					places << (places.IsEmpty() ? "" : ", ") << one;
					shown++;
					k = end + 1;
				}
				const GlitchGrade grade = GradeDoubt(pending->wav, recovered.doubtFrames,
					recovered.state.doubt);
				note.SetToFormat(B_TRANSLATE("not recovered: %d full reads and %d rereads; "
					"%d sectors still in doubt and %d never read. The most often read audio "
					"was kept; it isn't verified. Drives' reads combined: %d."),
					(int)recovered.passes, (int)recovered.rereads, (int)recovered.disputed,
					(int)recovered.unread, (int)recovered.drives);
				if (!places.IsEmpty())
					note << " " << B_TRANSLATE("Trouble at ") << places << ".";
				if (agreeCount > 0) {
					BString same;
					same.SetToFormat(B_TRANSLATE(" %d drives of different makes read it alike, but it "
						"doesn't match what CTDB has from other people's rips: a spot every drive "
						"misreads in the same way. Ripping the whole disc in one go may repair it "
						"from CTDB's recovery data."), (int)agreeCount);
					note << same;
				}
				if (!grade.text.IsEmpty())
					note << " " << B_TRANSLATE("Likely audibility: ") << grade.text;
				TrackRecord graded;
				if (LoadRecord(job.discID, track.number, graded)) {
					graded.audibility = grade.text;
					SaveRecord(graded);
				}
				if (targets.empty())
					note << " " << B_TRANSLATE("AccurateRip has nothing for this track to judge by.");
				recoveredHow = "recovered by rereading, NOT verified";
				state.Report(i, note, true);
				BString shortNote(B_TRANSLATE("doesn't match AccurateRip."));
				if (!targets.empty()) {
					// say what was tried, so "no match" isn't mistaken for "not tried"
					BString tried;
					tried.SetToFormat(B_TRANSLATE(" Tried %lld combinations of the readings "
						"(%d sectors in doubt) against it: none matched."),
						(long long)recovered.combinations, (int)recovered.disputed);
					shortNote << tried;
				}
				if (recovered.misaligned > 0) {
					BString lost;
					lost.SetToFormat(recovered.misaligned == 1 ? B_TRANSLATE(" %d other drive "
						"didn't line up with this one (check the offsets) and was left out.")
						: B_TRANSLATE(" %d other drives didn't line up with this one (check the "
						"offsets) and were left out."), (int)recovered.misaligned);
					shortNote << lost;
				}
				if (recovered.drives > 1) {
					BString drives;
					drives.SetToFormat(B_TRANSLATE(" Reads from %d drives combined."),
						(int)recovered.drives);
					shortNote << drives;
				}
				if (!places.IsEmpty())
					shortNote << " " << B_TRANSLATE("Trouble at ") << places << ".";
				state.ReportAlert(i, shortNote);
				BAutolock locker(state.lock);
				pending->uncertain = true;
				state.uncertain++;
				state.problems.insert(i);
			} else if (recovered.noAnswer) {
				deadReads++;
				state.Report(i, B_TRANSLATE("the drive stopped answering read commands, so "
					"this track could not be read."));
				BAutolock locker(state.lock);
				state.problems.insert(i);
			}
		} else if (job.careful) {
			// never falls back: that would pass off unchecked audio as checked
			CarefulResult result;
			int32 audioStart, audioEnd;
			AudioRange(job.album.tracks, audioStart, audioEnd);
			status = ReadTrackCareful(job.device, track.startFrame,
				(trackSize - kWaveHeader) / kCDFrameSize, job.readOffset, audioStart,
				audioEnd, pending->wav, cancel,
				[&](float part, CarefulStage stage) {
					const char* labels[] = { B_TRANSLATE("Reading"),
						B_TRANSLATE("Difficult spot"), B_TRANSLATE("Checking position"),
						B_TRANSLATE("Comparing"), B_TRANSLATE("Rereading") };
					if (reading != labels[stage]) {
						reading = labels[stage];
						changed = true;
					}
					// the first stage covers kParanoiaShare of the progress, comparing the rest
					const float share = stage == CAREFUL_READING || stage == CAREFUL_DIFFICULT
						? kParanoiaShare : 1 - kParanoiaShare;
					if (share != readShare) {
						// restart the measuring windows rather than mix two scales
						readShare = share;
						liveStart = spanStart = system_time();
						livePart = spanPart = part;
					}
					progress(part);
				}, take, result, job.readSpeed);
			if (status == B_TIMED_OUT) {
				state.Report(i, B_TRANSLATE("careful reading gave up: this drive takes seconds "
					"to give up on each bad sector, so rereading them would take hours. Try "
					"another drive."));
			} else if (status == B_IO_ERROR) {
				deadReads++;
				state.Report(i, B_TRANSLATE("the drive stopped answering read commands, so "
					"this track could not be read."));
				BAutolock locker(state.lock);
				state.troubled.insert(i);
				state.problems.insert(i);
			} else if (status == B_OK)
				deadReads = 0;
			if (status == B_OK) {
				for (const BString& note : CarefulNotes(result))
					state.Report(i, note);
				if (!result.Certain()) {
					BAutolock locker(state.lock);
					pending->uncertain = true;
					state.uncertain++;
					state.problems.insert(i);
				}
			}
		}
		bool direct = !job.careful && !job.recover && (job.directRead || hidden) && !job.device.IsEmpty()
			&& track.startFrame > 0
			&& (trackSize - kWaveHeader) % kCDFrameSize == 0;
		if (direct) {
			ReadProblems problems;
			// the offset may reach into neighbouring tracks, but not past the audio
			int32 audioStart, audioEnd;
			AudioRange(job.album.tracks, audioStart, audioEnd);
			status = ReadTrackDirect(job.device, track.startFrame,
				(trackSize - kWaveHeader) / kCDFrameSize, job.readOffset, audioStart,
				audioEnd, pending->wav, cancel,
				[&](const void* data, size_t size, float part) {
					take(data, size);
					progress(part);
				}, problems);
			if (problems.failedReads > 0) {
				// what this drive does with a bad sector, to compare drives afterwards
				BString facts;
				std::vector<std::pair<BString, BString> > fields;
				fields.push_back({ BString("drive"), job.driveName });
				fields.push_back({ BString("track"), BString() << (int32)track.number });
				facts.SetToFormat("%d", (int)problems.failedReads);
				fields.push_back({ BString("failed reads"), facts });
				facts.SetToFormat("%.1f", problems.errorTime / 1e6 / problems.failedReads);
				fields.push_back({ BString("seconds to fail each"), facts });
				facts.SetToFormat("%d/%d", (int)problems.unreadable.size(), (int)problems.skipped);
				fields.push_back({ BString("unreadable/not tried"), facts });
				LogDriveEvent("error handling", fields);
			}
			if (!problems.unreadable.empty()) {
				// the drive wouldn't give these sectors: silence stands in for them
				const BString places = FrameRanges(problems.unreadable, track.startFrame);
				BString long_;
				long_.SetToFormat(B_TRANSLATE("%d sectors could not be read, at %s. Silence was "
					"put in their place, so this track isn't right."),
					(int)problems.unreadable.size(), places.String());
				if (problems.skipped > 0) {
					// say why, and what it cost, so another drive can be chosen
					BString why;
					why.SetToFormat(B_TRANSLATE(" This drive takes about %.0f s to give up on "
						"each bad sector, so %d of them weren't even tried."),
						problems.failedReads > 0
							? problems.errorTime / 1e6 / problems.failedReads : 0.0,
						(int)problems.skipped);
					long_ << why;
				}
				state.Report(i, long_, true);
				BString shortNote;
				shortNote.SetToFormat(B_TRANSLATE("%d sectors couldn't be read, at %s."),
					(int)problems.unreadable.size(), places.String());
				state.ReportAlert(i, shortNote);
				BAutolock locker(state.lock);
				pending->uncertain = true;
				state.uncertain++;
				state.problems.insert(i);
				state.troubled.insert(i);
			}
			if (problems.Any()) {
				BString note;
				note.SetToFormat(B_TRANSLATE("reading needed %d retries and paused %d "
					"times (longest %.1f s). Worth a listen."), (int)problems.retries,
					(int)problems.pauses, problems.longestPause / 1e6);
				state.Report(i, note, true);
				const BString details = PauseDetails(problems, started, firstRead);
				if (!details.IsEmpty())
					state.Report(i, details, true);
				{
					BAutolock locker(state.lock);
					state.pauseNotes[i].SetToFormat(B_TRANSLATE("reading paused %d times "
						"(longest %.1f s)."), (int)problems.pauses, problems.longestPause / 1e6);
				}
				BAutolock locker(state.lock);
				state.troubled.insert(i);
			}
			firstRead = false;
			if (status != B_OK && status != B_CANCELED && problems.noAnswer) {
				// the drive answers no read command at all: no retry, and no fall back to the
				// file system, which asks it the same thing and may wait for ever
				BAutolock locker(state.lock);
				state.troubled.insert(i);
				state.problems.insert(i);
				deadReads++;
				state.Report(i, B_TRANSLATE("the drive answered no read command, so nothing of "
					"this track could be read. Haiku's driver may have reset the drive after "
					"it stayed busy; restarting the computer brings it back."));
			} else if (status != B_OK && status != B_CANCELED && !hidden) {
				{
					BAutolock locker(state.lock);
					state.troubled.insert(i);
				}
				// fall back, but say so: cdda-fs retries without telling anyone
				state.Report(i, BString(job.readOffset == 0
					? B_TRANSLATE("direct reading failed, so this track was read through "
						"Haiku's CD file system: ")
					: B_TRANSLATE("direct reading failed, so this track was read through "
						"Haiku's CD file system, without offset correction: "))
					<< strerror(status));
				pending->hash = kHashStart;
				liveStart = spanStart = system_time();
				livePart = spanPart = 0;
				direct = false;
			}
		}
		if (!job.careful && !job.recover && !direct && !hidden)
			status = CopyAudio(track.path, pending->wav, cancel, progress, &pending->hash);
		if (status == B_OK && !job.careful)
			deadReads = 0;
		const bigtime_t readEnd = system_time();
		readingTime += readEnd - readStart;
		const double gap = lastReadEnd > 0 ? (readStart - lastReadEnd) / 1e6 : -1;
		lastReadEnd = readEnd;
		state.ReadRate(0, false);
		pending->length = trackSize - kWaveHeader;
		if (status == B_OK && getenv("CDMASHER_DAMAGE") != NULL) {
			// test switch: "6:100,101;8:3000" scribbles over those sectors (counted from the
			// track's start) of those tracks, as a scratch would
			BString spec(getenv("CDMASHER_DAMAGE"));
			int32 at = 0;
			bool damaged = false;
			while (at < spec.Length()) {
				int32 end = spec.FindFirst(';', at);
				if (end < 0)
					end = spec.Length();
				BString part;
				spec.CopyInto(part, at, end - at);
				at = end + 1;
				const int32 colon = part.FindFirst(':');
				if (colon < 0 || atoi(part.String()) != track.number)
					continue;
				BFile file(pending->wav.String(), B_READ_WRITE);
				const char* sector = part.String() + colon + 1;
				while (*sector != '\0' && file.InitCheck() == B_OK) {
					char* stop;
					const long number = strtol(sector, &stop, 10);
					if (stop == sector)
						break;
					std::vector<uint8> noise(kCDFrameSize);
					uint32 seed = 977 + number;
					for (uint8& byte : noise) {
						seed = seed * 1664525u + 1013904223u;
						byte = seed >> 24;
					}
					file.WriteAt(kWaveHeader + (off_t)number * kCDFrameSize, noise.data(),
						noise.size());
					damaged = true;
					sector = *stop == ',' ? stop + 1 : stop;
				}
			}
			if (damaged) {
				pending->hash = kHashStart;
				BFile in(pending->wav.String(), B_READ_ONLY);
				std::vector<uint8> buffer(256 * 1024);
				in.Seek(kWaveHeader, SEEK_SET);
				ssize_t bytes;
				while ((bytes = in.Read(buffer.data(), buffer.size())) > 0)
					HashSamples(pending->hash, buffer.data(), bytes);
			}
		}
		if (status == B_OK) {
			TrackLog& log = state.logs[i];
			uint32 crc = 0;
			bool hasCRC = SamplesCRC(pending->wav, crc);
			if (job.replayGain && !hidden) {
				Loudness measured;
				MeasureLoudness(pending->wav, measured);
				BAutolock locker(state.lock);
				state.loud[i] = measured;
			}
			BString accurate;
			const int32 number = track.number - job.firstTrack;
			uint32 v1 = 0, v2 = 0;
			if (accurateRip.found && !hidden && number >= 0 && number < discTracks
				&& !accurateRip.tracks[number].empty()
				&& AccurateRipChecksums(pending->wav, number == 0, number == discTracks - 1,
					v1, v2)) {
				if (getenv("CDMASHER_AR_FAKE") != NULL) {
					v1 ^= 0x5a5a5a5a;	// test switch: pretend the checksums differ
					v2 ^= 0x5a5a5a5a;
				}
				int32 version = 0, matchedSet = -1;
				const int32 confidence = AccurateRipMatchSet(accurateRip, number, v1, v2, version,
					matchedSet);
				// a track that matches nothing may be the same audio at another offset
				int32 shift = 0, shiftSet = -1;
				const bool shifted = confidence < 0 && !job.recover
					&& AccurateRipFindOffset(accurateRip, number, pending->wav, 3000, shift,
						shiftSet);
				BAutolock locker(state.lock);
				state.arTotal++;
				state.checkedTracks.insert(i);
				state.arSet[i] = matchedSet;
				if (shifted) {
					state.offsetShift[i] = shift;
					state.hasShift[i] = 1;
				}
				if (confidence >= 0) {
					state.verifiedTracks.insert(i);
					// a track that verifies needs no record of an earlier struggle
					if (!job.discID.IsEmpty() && !job.recover)
						RemoveRecord(job.discID, track.number);
					state.arVerified++;
					if (state.arVerified == 1 || confidence < state.arLowest)
						state.arLowest = confidence;
					pending->arState = 1;
					state.logs[i].arCheck = CHECK_VERIFIED;
					state.logs[i].arConfidence = confidence;
					accurate.SetToFormat("matches (version %d checksum %08" B_PRIX32
						", confidence %d)", (int)version, version == 2 ? v2 : v1,
						(int)confidence);
					// verified, so there is nothing for careful reading to settle
					state.troubled.erase(i);
					if (pending->uncertain) {
						pending->uncertain = false;
						state.uncertain--;
						state.problems.erase(i);
					}
				} else {
					pending->arState = 2;
					state.logs[i].arCheck = CHECK_NO_MATCH;
					state.logs[i].arMismatch = true;
					state.arMismatches.insert(i);
					accurate.SetToFormat("does NOT match any of its %d submissions "
						"(computed %08" B_PRIX32 " and %08" B_PRIX32 ")",
						(int)accurateRip.tracks[number].size(), v1, v2);
					if (!job.careful && !job.recover) {
						if (state.troubled.count(i) == 0)
							state.mismatchOnly.insert(i);
						state.troubled.insert(i);
					}
				}
			} else if (accurateRip.found && !hidden) {
				BAutolock locker(state.lock);
				if (number >= 0 && number < discTracks)
					state.arTotal++;
				state.logs[i].arCheck = CHECK_NO_RESULTS;
				accurate = "no submissions for this track";
			}
			else if (!accurateRip.found && !hidden && !accurateRip.note.IsEmpty()) {
				accurate = BString("not checked, ") << accurateRip.note;
				// the lookup was answered: the database has nothing for the disc
				if (state.arState == 1) {
					BAutolock locker(state.lock);
					state.logs[i].arCheck = CHECK_NO_RESULTS;
				}
			} else if (!accurateRip.found && !hidden && state.arState == 1) {
				BAutolock locker(state.lock);
				state.logs[i].arCheck = CHECK_NO_RESULTS;
			}
			BString ctdbText;
			if (job.checkCTDB && !hidden && number >= 0 && number < discTracks) {
				if (ctdb.found && hasCRC) {
					const int32 agreeing = CTDBMatchTrack(ctdb, number, discTracks, pending->wav, crc);
					BAutolock locker(state.lock);
					state.ctdbTotal++;
					state.checkedTracks.insert(i);
					if (agreeing >= 0) {
						state.verifiedTracks.insert(i);
						// a match with other people's rips outweighs one database's doubt
						if (pending->arState == 2) {
							pending->arState = 0;
							state.arMismatches.erase(i);
						}
						// the track is verified: it is not one to read again, and an earlier
						// struggle with it is over
						state.mismatchOnly.erase(i);
						if (!job.discID.IsEmpty() && !job.recover)
							RemoveRecord(job.discID, track.number);
						state.ctdbVerified++;
						if (state.ctdbVerified == 1 || agreeing < state.ctdbLowest)
							state.ctdbLowest = agreeing;
						pending->ctdbState = 1;
						log.ctdbCheck = CHECK_VERIFIED;
						log.ctdbConfidence = agreeing;
						ctdbText.SetToFormat("matches (confidence %d)", (int)agreeing);
						// verified, so there is nothing for careful reading to settle
						state.troubled.erase(i);
						if (pending->uncertain) {
							pending->uncertain = false;
							state.uncertain--;
							state.problems.erase(i);
						}
					} else {
						log.ctdbCheck = CHECK_NO_MATCH;
						ctdbText.SetToFormat("does NOT match any of its %d entries",
							(int)ctdb.entries.size());
					}
				} else if (!ctdb.found && !ctdb.note.IsEmpty()) {
					ctdbText = BString("not checked, ") << ctdb.note;
					if (state.ctdbState == 1) {
						BAutolock locker(state.lock);
						log.ctdbCheck = CHECK_NO_RESULTS;
					}
				} else if (!ctdb.found && state.ctdbState == 1) {
					BAutolock locker(state.lock);
					log.ctdbCheck = CHECK_NO_RESULTS;
				}
			}
			if (repairEngine && regions[i].number >= 0) {
				FeedRepair(*repairEngine, pending->wav, regions[i].startSample);
				repairFed++;
			}
			BAutolock locker(state.lock);
			log.ctdb = ctdbText;
			log.crc = crc;
			log.hasCRC = hasCRC;
			log.accurate = accurate;
			log.waited = waited;
			log.gap = gap;
			log.readTime = (readEnd - readStart) / 1e6;
			log.method = !recoveredHow.IsEmpty() ? recoveredHow.String()
				: !job.careful ? (direct ? "directly from the drive"
					: "through Haiku's CD file system")
				: pending->uncertain ? "careful, UNCERTAIN (see notes)"
				: "careful, and a second read agreed";
		}

		if (inImage && image.ok) {
			if (status == B_OK && AppendToImage(image, pending->wav))
				image.tracks++;
			else if (status != B_CANCELED)
				image.ok = false;
		}

		if (hidden && status == B_OK && silent) {
			BEntry(pending->wav.String()).Remove();
			delete pending;
			release_sem(state.slots);
			state.Report(i, B_TRANSLATE("only silence before track 1, so nothing was saved."));
			for (const Output* output : wanted)
				state.Log(i, *output, "nothing saved: only silence");
			state.Progress(i, STAGE_FINISHED, B_TRANSLATE("Silent"), 1);
			continue;
		}

		if (status != B_OK) {
			BEntry(pending->wav.String()).Remove();
			delete pending;
			release_sem(state.slots);
			if (status != B_CANCELED) {
				state.Report(i,
					BString(B_TRANSLATE("couldn't read the track: ")) << strerror(status));
				if (!job.careful) {
					BAutolock locker(state.lock);
					state.troubled.insert(i);
				}
				for (const Output* output : wanted) {
					state.Log(i, *output,
						BString("FAILED: couldn't read the track: ") << strerror(status));
				}
				{
					BAutolock locker(state.lock);
					state.failed += wanted.size();
					state.problems.insert(i);
				}
				state.Progress(i, STAGE_FINISHED, B_TRANSLATE("Failed"), 1);
			}
			continue;
		}

		if (readOnly) {
			BEntry(pending->wav.String()).Remove();
			delete pending;
			release_sem(state.slots);
			state.Progress(i, STAGE_FINISHED, B_TRANSLATE("Done"), 1);
			continue;
		}

		if (repairEngine && regions[i].number >= 0 && pending->ctdbState != 1
				&& pending->arState != 1) {
			// it may be mended once the whole disc has been read, so it waits
			state.Progress(i, STAGE_WAITING, B_TRANSLATE("Waiting: repair check"), 0.6f);
			deferred.push_back({ pending, wanted });
			release_sem(state.slots);
			continue;
		}
		state.Progress(i, STAGE_WAITING, B_TRANSLATE("Waiting: encode"), 0.6f);
		for (const Output* output : wanted) {
			EncodeTask task = { pending, output };
			if (write_port(state.tasks, 0, &task, sizeof(task)) != B_OK) {
				{
					BAutolock locker(state.lock);
					state.failed++;
					state.problems.insert(i);
					pending->failed = true;
				}
				FinishOutput(state, pending);
			}
		}
	}

	// whatever didn't verify may be repairable now that the whole disc has been read
	if (repairEngine && !cancel) {
		int32 unverified = 0;
		{
			BAutolock locker(state.lock);
			for (size_t t = 0; t < regions.size(); t++) {
				if (regions[t].number >= 0 && state.verifiedTracks.count(t) == 0)
					unverified++;
			}
		}
		if (unverified > 0) {
			BString why;
			if (repairFed != repairNeeded) {
				why = B_TRANSLATE("not every track was read in this session.");
			} else {
				for (const DeferredTrack& d : deferred)
					state.Progress(d.work->index, STAGE_WAITING, B_TRANSLATE("Repairing"), 0.6f);
				if (!RepairDisc(state, ctdb, *repairEngine, repairStride, repairNpar, regions,
						deferred, imageWanted && image.ok ? &image : NULL, why) && why.IsEmpty())
					why = B_TRANSLATE("it wasn't possible.");
				// a mended track should now match AccurateRip too, which couldn't be checked
				// while it was damaged
				if (why.IsEmpty() && accurateRip.found) {
					for (const DeferredTrack& d : deferred) {
						if (!d.work->repaired)
							continue;
						const int32 t = d.work->index;
						const int32 number = regions[t].number;
						uint32 v1 = 0, v2 = 0;
						if (number < 0 || number >= discTracks || accurateRip.tracks[number].empty()
								|| !AccurateRipChecksums(d.work->wav, number == 0,
									number == discTracks - 1, v1, v2))
							continue;
						int32 version = 0;
						const int32 confidence = AccurateRipMatch(accurateRip, number, v1, v2,
							version);
						BAutolock locker(state.lock);
						if (confidence < 0)
							continue;
						state.arVerified++;
						if (state.arVerified == 1 || confidence < state.arLowest)
							state.arLowest = confidence;
						d.work->arState = 1;
						state.logs[t].arConfidence = confidence;
						state.logs[t].arMismatch = false;
						state.arMismatches.erase(t);
					}
				}
			}
			if (!why.IsEmpty()) {
				state.Report(-1, BString(B_TRANSLATE("Repair with the CTDB recovery data: "))
					<< why);
				for (const DeferredTrack& d : deferred)
					state.Progress(d.work->index, STAGE_WAITING, B_TRANSLATE("Waiting: repair check"),
						0.6f);
			}
		}
	}
	for (DeferredTrack& d : deferred) {
		if (cancel) {
			BEntry(d.work->wav.String()).Remove();
			delete d.work;
			continue;
		}
		status_t slot;
		do {
			slot = acquire_sem_etc(state.slots, 1, B_RELATIVE_TIMEOUT, 200000);
		} while ((slot == B_TIMED_OUT || slot == B_INTERRUPTED) && !cancel);
		if (slot != B_OK) {
			BEntry(d.work->wav.String()).Remove();
			delete d.work;
			continue;
		}
		for (const Output* output : d.outputs) {
			EncodeTask task = { d.work, output };
			if (write_port(state.tasks, 0, &task, sizeof(task)) != B_OK) {
				{
					BAutolock locker(state.lock);
					state.failed++;
					state.problems.insert(d.work->index);
					d.work->failed = true;
				}
				FinishOutput(state, d.work);
			}
		}
	}
	{
		BAutolock locker(state.lock);
		state.readingDone = true;
	}

	// a closed port still hands out what's queued, then tells the workers to finish
	close_port(state.tasks);
	for (thread_id worker : workers) {
		status_t result;
		wait_for_thread(worker, &result);
	}
	delete_port(state.tasks);
	delete_sem(state.slots);
	if (imageWanted) {
		if (cancel) {
			image.file.Unset();
			BEntry(image.raw.String()).Remove();
		} else
			FinishImage(state, *imageOutput, imagePath, image);
	}

	// only if it's empty
	for (const Output& output : job.outputs)
		RemoveWorkingFolder(job, output);

	for (const BString& file : { state.cover, state.mp3Cover, state.losslessCover }) {
		if (!file.IsEmpty())
			BEntry(file.String()).Remove();
	}

	// the album's loudness, when every track of the album was ripped just now
	if (job.replayGain && !cancel && state.failed == 0 && job.retry.empty()) {
		std::vector<const Loudness*> all;
		bool complete = true;
		double peak = 0;
		for (size_t t = 0; t < job.album.tracks.size(); t++) {
			if (job.album.tracks[t].number == 0)
				continue;
			if (!job.album.tracks[t].selected || !state.loud[t].valid)
				complete = false;
			else {
				all.push_back(&state.loud[t]);
				peak = std::max(peak, state.loud[t].peak);
			}
		}
		const double album = complete && !all.empty() ? IntegratedLoudness(all) : -1000;
		if (album > -1000) {
			for (const auto& saved : state.saved) {
				TagFields fields;
				AddGainFields(fields, "ALBUM", album, peak, (Format)saved.first.second);
				AddTagFields(saved.second, fields);
			}
		}
	}

	// What a mismatch with the database means depends on what the rest of the disc did
	bool offsetHintValid = false;
	int32 offsetHint = 0;
	// one track alone says nothing about the rest of the disc, so there is nothing to infer
	if (accurateRip.found && !job.careful && !job.recover && !cancel
			&& !state.mismatchOnly.empty() && state.checkedTracks.size() >= 2) {
		std::map<int32, int32> sets;
		for (int32 set : state.arSet) {
			if (set >= 0)
				sets[set]++;
		}
		std::set<int32> mismatching;
		for (int32 t : state.mismatchOnly) {
			// a track the other database verified isn't in doubt
			if (state.verifiedTracks.count(t) == 0)
				mismatching.insert(t);
		}
		// a few tracks ripped alone can all miss, yet the rest of the disc is known to match: then
		// they are in doubt, and not a sign of another pressing
		if (sets.empty() && !job.pressingKnown) {
			// nothing on the disc matched: another pressing, or an offset the list doesn't know
			std::set<int32> shifts;
			for (int32 t : mismatching) {
				if (state.hasShift[t] && state.offsetShift[t] != 0)
					shifts.insert(state.offsetShift[t]);
			}
			if (shifts.size() == 1) {
				offsetHintValid = true;
				offsetHint = *shifts.begin();
			}
			for (int32 t : mismatching) {
				state.troubled.erase(t);
				state.arMismatches.erase(t);
			}
			state.quietNotes << B_TRANSLATE("None of the tracks matched AccurateRip's records "
				"for this disc. It is probably another pressing than theirs.");
			if (offsetHintValid) {
				BString hint;
				hint.SetToFormat(B_TRANSLATE(" The audio does line up with a record when moved by "
					"%d samples, so the drive's offset may be off by that much, or the other "
					"pressing is cut differently."), (int)offsetHint);
				state.quietNotes << hint;
			}
			state.quietNotes << "\n";
		} else {
			int32 dominant = -1, most = 0;
			for (const auto& entry : sets) {
				if (entry.second > most) {
					most = entry.second;
					dominant = entry.first;
				}
			}
			std::set<int32> strong;
			for (int32 t : mismatching) {
				const int32 number = job.album.tracks[t].number - job.firstTrack;
				int32 expected = -1;
				if (number >= 0 && number < discTracks) {
					for (const ARSubmission& submission : accurateRip.tracks[number]) {
						if (submission.set == dominant)
							expected = std::max<int32>(expected, submission.confidence);
					}
				}
				if (expected >= 3)
					strong.insert(t);
			}
			// many mismatches point at the disc or the offset, not at a bad read of each: a third
			// of the disc at most, and only where most of it verified
			const size_t allowed = std::max<size_t>(3, job.album.tracks.size() / 3);
			const bool redoAtOnce = strong.size() <= allowed
				&& state.verifiedTracks.size() * 2 >= job.album.tracks.size();
			if (redoAtOnce)
				state.autoRedo = strong;
			for (int32 t : strong) {
				// they are read again at once, or else they stay in doubt and are offered
				if (redoAtOnce)
					state.troubled.erase(t);
				BString line;
				line.SetToFormat(B_TRANSLATE("the other tracks match one pressing's records, "
					"and this one doesn't match what several other rips of it have."));
				state.Report(t, line, true);
			}
		}
	}

	// a track the drive had trouble reading is read again carefully at once, whatever else is
	// known of the disc; one that verified needs nothing, and one that couldn't be read at all
	// would only stall the drive again
	if (!job.careful && !job.recover && !cancel) {
		std::vector<int32> trouble;
		for (int32 t : state.troubled) {
			if (state.mismatchOnly.count(t) == 0 && state.problems.count(t) == 0
					&& state.verifiedTracks.count(t) == 0 && state.autoRedo.count(t) == 0)
				trouble.push_back(t);
		}
		for (int32 t : trouble) {
			state.autoRedo.insert(t);
			state.autoRedoReading.insert(t);
		}
	}

	// a track that didn't verify on a disc where others did is remembered, so the disc is
	// recognised in another drive, or another day
	// A few tracks matching a database say little of the rest of the disc: one old rip of another
	// pressing can match the odd track that begins and ends in silence. Only when about half
	// the checked tracks verified, or the disc is known to verify, are the others in doubt.
	const bool restVerified = job.pressingKnown || (!state.verifiedTracks.empty()
		&& state.verifiedTracks.size() * 2 >= state.checkedTracks.size());
	if (!job.recover && !job.retry.size() && !cancel && !job.discID.IsEmpty()
			&& (restVerified || !state.problems.empty())) {
		BString driveKey(job.driveName);
		const int32 comma = driveKey.FindFirst(", firmware");
		if (comma > 0)
			driveKey.Truncate(comma);
		for (size_t i = 0; i < state.logs.size() && i < job.album.tracks.size(); i++) {
			const Track& track = job.album.tracks[i];
			if (track.number < job.firstTrack || state.checkedTracks.count(i) == 0
					|| state.verifiedTracks.count(i) > 0)
				continue;
			if (!restVerified && state.problems.count(i) == 0)
				continue;
			TrackRecord kept;
			LoadRecord(job.discID, track.number, kept);
			kept.discID = job.discID;
			kept.album = BString(job.album.artist) << " - " << job.album.title;
			kept.title = track.title;
			kept.trackNumber = track.number;
			kept.firstTrack = job.firstTrack;
			kept.toc = TrimToc(job.toc, job.firstTrack);
			kept.firstOnDisc = track.number == job.firstTrack;
			kept.lastOnDisc = track.number - job.firstTrack == discTracks - 1;
			if (kept.created == 0)
				kept.created = time(NULL);
			kept.updated = time(NULL);
			if (!driveKey.IsEmpty() && std::find(kept.drives.begin(), kept.drives.end(), driveKey)
					== kept.drives.end())
				kept.drives.push_back(driveKey);
			kept.files.clear();
			for (const LogFile& file : state.logs[i].files) {
				if (file.attempted)
					kept.files.push_back({ BString(FormatName(file.format)), file.path });
			}
			if (!kept.files.empty())
				SaveRecord(kept);
		}
	}

	// each database's verdict on each saved file, final now the whole disc is known
	for (size_t i = 0; i < state.logs.size(); i++) {
		const TrackLog& log = state.logs[i];
		const bool doubt = state.problems.count(i) > 0 || log.method.StartsWith("careful, UNCERTAIN")
			|| (restVerified && state.verifiedTracks.count(i) == 0);
		auto verdict = [&](int32 check, int32 confidence) {
			if (confidence >= 0 || check == CHECK_VERIFIED)
				return "Verified";
			if (check == CHECK_NO_MATCH)
				return doubt ? "Suspect" : "Mismatch";
			return check == CHECK_NO_RESULTS ? "Not in database" : "Not checked";
		};
		const BString accurate(verdict(log.arCheck, log.arConfidence));
		const BString database(verdict(log.ctdbCheck, log.ctdbConfidence));
		for (const LogFile& file : log.files) {
			BNode node(file.path.String());
			if (!file.attempted || node.InitCheck() != B_OK)
				continue;
			// only what differs: a value already there is left alone
			std::lock_guard<std::mutex> lock(sAttributeLock);
			BString there;
			if (node.ReadAttrString("Rip:AccurateRip", &there) != B_OK || there != accurate)
				node.WriteAttrString("Rip:AccurateRip", &accurate);
			if (node.ReadAttrString("Rip:CTDB", &there) != B_OK || there != database)
				node.WriteAttrString("Rip:CTDB", &database);
		}
	}

	BString report;
	if (!WriteRipLogs(job, state.logs, state.reports, startedAt, cancel, state.imageNote,
			BString(state.discReport) << state.quietNotes))
		report << B_TRANSLATE("A rip log couldn't be saved.") << "\n";
	if (state.cover.IsEmpty() && !job.coverPath.IsEmpty())
		report << B_TRANSLATE("The cover image couldn't be used.") << "\n";
	if (workers.empty())
		report << B_TRANSLATE("The encoding threads couldn't be started.") << "\n";
	report << state.discReport;
	// the log has every note; the alert only what needs a decision
	for (size_t i = 0; i < state.alertReports.size(); i++) {
		report << state.alertReports[i];
		if (!state.pauseNotes[i].IsEmpty() && state.verifiedTracks.count(i) == 0) {
			report << job.album.tracks[i].number << ". " << job.album.tracks[i].title << ": "
				<< state.pauseNotes[i] << "\n";
		}
	}

	BMessage message(kMsgRipFinished);
	message.AddInt32("ok", state.ok);
	message.AddInt32("failed", state.failed);
	message.AddInt32("skipped", state.skipped);
	message.AddInt32("uncertain", state.uncertain);
	for (int32 index : state.troubled)
		message.AddInt32("troubled", index);
	for (int32 index : state.problems)
		message.AddInt32("problem", index);
	for (int32 index : state.arMismatches)
		message.AddInt32("ar mismatch", job.album.tracks[index].number);
	if (!state.imagePath.IsEmpty())
		message.AddString("image", state.imagePath);
	message.AddInt32("ar state", state.arState);
	message.AddInt32("ar verified", state.arVerified);
	message.AddInt32("ar total", state.arTotal);
	message.AddInt32("ar lowest", state.arLowest);
	message.AddInt32("verified", state.verifiedTracks.size());
	message.AddInt32("checked", state.checkedTracks.size());
	message.AddInt32("ctdb state", state.ctdbState);
	message.AddInt32("ctdb verified", state.ctdbVerified);
	message.AddInt32("ctdb total", state.ctdbTotal);
	message.AddInt32("ctdb lowest", state.ctdbLowest);
	message.AddInt32("repaired tracks", state.repairedTracks);
	message.AddInt32("repaired sectors", state.repairedSectors);
	for (const RetryEntry& entry : state.retained) {
		BMessage one;
		one.AddInt32("track", entry.index);
		one.AddInt32("format", entry.format);
		one.AddString("wav", entry.wav);
		one.AddInt64("length", entry.length);
		one.AddInt64("hash", (int64)entry.hash);
		one.AddString("method", entry.method);
		one.AddInt64("crc", entry.crc);
		one.AddInt32("ar", entry.arConfidence);
		one.AddInt32("ctdb", entry.ctdbConfidence);
		one.AddBool("armm", entry.arMismatch);
		one.AddBool("uncertain", entry.uncertain);
		message.AddMessage("retry", &one);
	}
	for (const auto& file : state.kept) {
		message.AddString("kept", file.second);
		message.AddInt32("kept format", file.first.second);
	}
	for (const auto& file : state.saved) {
		message.AddString("saved", file.second);
		message.AddInt32("saved format", file.first.second);
	}
	for (int32 index : state.autoRedo)
		message.AddInt32("auto redo", job.album.tracks[index].number);
	for (int32 index : state.autoRedoReading)
		message.AddInt32("auto redo reading", job.album.tracks[index].number);
	message.AddBool("offset hint valid", offsetHintValid);
	message.AddInt32("offset hint", offsetHint);
	message.AddBool("canceled", cancel);
	message.AddBool("careful", job.careful || job.recover);
	message.AddBool("recovered", job.recover);
	message.AddInt32("merge drives", state.mergeDrives);
	message.AddString("report", report);
	message.AddInt64("elapsed", system_time() - started);
	message.AddInt64("reading", readingTime);
	message.AddInt64("encoding", state.encodingTime);
	state.AddSpeeds(message);
	target.SendMessage(&message, (BHandler*)NULL, 2000000);
}
