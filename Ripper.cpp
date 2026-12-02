#include "Ripper.h"

#include "CarefulReader.h"
#include "DriveInfo.h"
#include "RipLog.h"
#include "Tags.h"

#include <Autolock.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Locker.h>
#include <Message.h>
#include <Node.h>
#include <NodeInfo.h>
#include <OS.h>
#include <Path.h>
#include <TranslationUtils.h>
#include <Volume.h>
#include <fs_info.h>

#include <algorithm>
#include <map>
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


const char*
Extension(Format format)
{
	static const char* kExtensions[] = { "mp3", "flac", "m4a", "m4a", "ogg", "opus" };
	return kExtensions[format];
}


const char*
FormatName(Format format)
{
	static const char* kNames[] = { "MP3", "FLAC", "ALAC", "AAC", "Ogg Vorbis", "Opus" };
	return format >= 0 && format < FORMAT_COUNT ? kNames[format] : "";
}


bool
IsLossy(Format format)
{
	return format != FORMAT_FLAC && format != FORMAT_ALAC;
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
OutputPath(const Album& album, const Track& track, const Output& output)
{
	BString path(output.folder);
	path << "/" << RelativePath(album, track, Extension(output.format),
		IsPortableVolume(output.folder));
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
struct RipFacts {
	BString	method;
	BString	check;
	BString	crc;
	BString	drive;
	BString	disc;
	bool	offsetApplied = false;
	int32	offset = 0;
	time_t	date = 0;
};


// Returns false if the volume refused any attribute.
static bool
WriteAttributes(const BString& path, const Album& album, const Track& track, Format format,
	const RipFacts& facts)
{
	BNode node(path.String());
	if (node.InitCheck() != B_OK)
		return false;

	bool complete = true;
	auto text = [&](const char* name, const BString& value) {
		if (!value.IsEmpty() && node.WriteAttrString(name, &value) != B_OK)
			complete = false;
	};
	auto number = [&](const char* name, int32 value) {
		if (value > 0 && node.WriteAttr(name, B_INT32_TYPE, 0, &value, sizeof(value))
				!= sizeof(value))
			complete = false;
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
	if (node.WriteAttr("Audio:Track", B_INT32_TYPE, 0, &trackNumber, sizeof(trackNumber))
			!= sizeof(trackNumber))
		complete = false;
	number("Audio:Disc", album.disc);
	int64 length = track.length;
	if (node.WriteAttr("Media:Length", B_INT64_TYPE, 0, &length, sizeof(length))
			!= sizeof(length))
		complete = false;

	// how the file came to be, apart from what it is
	text("Rip:Check", facts.check);
	text("Rip:Method", facts.method);
	text("Rip:CRC", facts.crc);
	text("Rip:Drive", facts.drive);
	text("Rip:Disc", facts.disc);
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


// Copies the cover into the work folder, converting it only when a size limit
// or its file type requires that. A limit of 0 keeps the original.
static BString
PrepareCover(const BString& cover, int limit, const BString& workFolder, const char* name,
	const std::atomic<bool>& cancel)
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
	if (fits && type != NULL && size <= kMaxCoverSize) {
		// the copy has a name that flac's --picture option can't misread
		target << (strcmp(type, "image/png") == 0 ? ".png" : ".jpg");
		return CopyAudio(cover, target, cancel, [](float) {}) == B_OK ? target : BString();
	}

	target << ".jpg";
	int edge = limit > 0 ? limit : kLargestEdge;
	BString scale;
	scale.SetToFormat("scale='min(%d,iw)':'min(%d,ih)':force_original_aspect_ratio=decrease",
		edge, edge);
	if (RunProcess({ "ffmpeg", "-nostdin", "-v", "error", "-y", "-i", cover, "-vf", scale,
			"-frames:v", "1", "-pix_fmt", "yuvj420p", "-q:v", "2", target }, nullptr, NULL,
			&cancel) != B_OK)
		return "";
	return target;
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


off_t
EmbeddedCoverSize(const BString& cover, int32 edge)
{
	BPath work;
	find_directory(B_USER_CACHE_DIRECTORY, &work);
	work.Append("CDMasher/sizes");
	create_directory(work.Path(), 0755);

	// each thread converts under its own name
	BString name;
	name << find_thread(NULL);
	std::atomic<bool> cancel(false);
	BString prepared = PrepareCover(cover, edge, work.Path(), name, cancel);
	off_t size = -1;
	if (!prepared.IsEmpty()) {
		BEntry entry(prepared.String());
		if (entry.GetSize(&size) != B_OK)
			size = -1;
		entry.Remove();
	}
	return size;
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


struct TrackWork {
	int32		index;
	BString		wav;
	int64		length = 0;		// of the samples, as read from the disc
	uint64		hash = kHashStart;
	int32		outputs = 0;
	int32		remaining = 0;	// guarded by the state's lock, like "failed"
	bool		failed = false;
	bool		uncertain = false;	// careful reading couldn't vouch for the audio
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
		logs(job.album.tracks.size())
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
	std::vector<TrackLog>		logs;
	std::set<int32>				troubled;	// tracks ordinary reading struggled with
	std::set<int32>				problems;	// tracks that failed or stayed uncertain
	time_t						startedAt = 0;
	std::map<std::pair<int32, int32>, BString> saved;	// by track and format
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

	void Report(int32 index, const BString& reason)
	{
		BAutolock locker(lock);
		const Track& track = job.album.tracks[index];
		reports[index] << track.number << ". " << track.title << ": " << reason << "\n";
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
			if (job.careful && newStage == STAGE_READING)
				message.AddString("stage", status);
			message.AddFloat("done", total > 0 ? done / total : 0);
			message.AddString("summary", summary);
			AddSpeeds(message);
		}
		// never wait on the window: it may be waiting for this job to stop
		target.SendMessage(&message, (BHandler*)NULL, 0);
	}
};


// hidden, and in the output folder so a finished file only has to be renamed
static BString
WorkingFolder(const Output& output)
{
	BString folder(output.folder);
	folder << "/.cdmasher-work";
	return folder;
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
	BString working = WorkingFolder(output);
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
	if (status == B_OK && output.format == FORMAT_MP3 && !state.mp3Cover.IsEmpty())
		status = AttachPicture(partial, state.mp3Cover);
	if (status == B_OK && !WriteExtraTags(partial, job.album, track, TrackTotal(job.album),
			output.format, state.mp3Cover)) {
		status = B_IO_ERROR;
		errors = B_TRANSLATE("the tags couldn't be written");
	}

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
			facts.method = log.method.StartsWith("careful") ? "Careful"
				: log.method.StartsWith("directly") ? "Direct" : "CD file system";
			facts.check = facts.method == "Careful"
				? (work.uncertain ? "Uncertain" : "Second read agreed") : "Single read";
			if (log.hasCRC)
				facts.crc.SetToFormat("%08" B_PRIX32, log.crc);
		}
		// the offset only counts when the drive was read directly
		facts.offsetApplied = facts.method != "CD file system";
		facts.offset = job.readOffset;
		facts.disc = job.discID;
		facts.drive = job.driveName;
		int32 firmware = facts.drive.FindFirst(", firmware");
		if (firmware >= 0)
			facts.drive.Truncate(firmware);
		facts.date = state.startedAt;
		attributes = WriteAttributes(partial, job.album, track, output.format, facts);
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
			file << "/cover" << (state.cover.EndsWith(".png") ? ".png" : ".jpg");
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
		}
	}
}


// Counts an output as dealt with, and finishes the track after its last one.
static void
FinishOutput(RipState& state, TrackWork* work)
{
	bool last;
	bool failed;
	bool uncertain;
	int32 left;
	{
		BAutolock locker(state.lock);
		uncertain = work->uncertain;
		left = --work->remaining;
		last = left == 0;
		failed = work->failed;
	}
	if (!state.cancel) {
		if (last) {
			state.Progress(work->index, STAGE_FINISHED, failed ? B_TRANSLATE("Failed")
				: uncertain ? B_TRANSLATE("Uncertain") : B_TRANSLATE("Done"), 1);
		} else {
			state.Progress(work->index, STAGE_ENCODING, B_TRANSLATE("Encoding"),
				0.6f + 0.4f * (work->outputs - left) / work->outputs);
		}
	}
	if (last) {
		BEntry(work->wav.String()).Remove();
		delete work;
		release_sem(state.slots);
	}
}


// Each worker takes the next file to encode from the shared port until the port
// is closed and empty.
static int32
EncodeWorker(void* data)
{
	RipState& state = *static_cast<RipState*>(data);
	EncodeTask task;
	int32 code;
	while (read_port(state.tasks, &code, &task, sizeof(task)) == (ssize_t)sizeof(task)) {
		bigtime_t start = system_time();
		if (!state.cancel)
			EncodeOutput(state, *task.work, *task.output);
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

	BPath work;
	find_directory(B_USER_CACHE_DIRECTORY, &work);
	work.Append("CDMasher/work");
	create_directory(work.Path(), 0755);

	RipState state(job, target, cancel);
	state.startedAt = startedAt;
	state.cover = PrepareCover(job.coverPath, 0, work.Path(), "cover", cancel);
	auto sized = [&](int32 edge, const char* name) {
		if (edge < 0)
			return BString();
		return edge == 0 ? state.cover
			: PrepareCover(job.coverPath, edge, work.Path(), name, cancel);
	};
	state.mp3Cover = sized(job.mp3CoverEdge, "cover-mp3");
	state.losslessCover = sized(job.losslessCoverEdge, "cover-lossless");
	for (const Track& track : job.album.tracks)
		state.total += track.selected ? 1 : 0;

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
	for (size_t i = 0; i < job.album.tracks.size() && !cancel && !workers.empty(); i++) {
		const Track& track = job.album.tracks[i];
		if (!track.selected)
			continue;

		std::vector<const Output*> wanted;
		int32 existing = 0;
		for (const Output& output : job.outputs) {
			if (!job.replace && BEntry(OutputPath(job.album, track, output).String()).Exists()) {
				existing++;
				state.Log(i, output, "kept the existing file, not checked", false);
			} else
				wanted.push_back(&output);
		}
		{
			BAutolock locker(state.lock);
			state.skipped += existing;
		}
		if (wanted.empty()) {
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
		BString reading(B_TRANSLATE("Reading"));
		bool changed = false;
		auto progress = [&](float part) {
			bigtime_t now = system_time();
			if (now - liveStart >= kLiveSpan) {
				state.ReadRate((double)(part - livePart) * trackSize * 1000000
					/ (now - liveStart), false);
				liveStart = now;
				livePart = part;
			}
			if (now - spanStart >= kSpeedSpan) {
				state.ReadRate((double)(part - spanPart) * trackSize * 1000000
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
		if (job.careful) {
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
					progress(part);
				}, take, result);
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
		bool direct = !job.careful && (job.directRead || hidden) && !job.device.IsEmpty()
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
			if (problems.Any()) {
				BString note;
				note.SetToFormat(B_TRANSLATE("reading needed %d retries and paused %d "
					"times (longest %.1f s). Worth a listen."), (int)problems.retries,
					(int)problems.pauses, problems.longestPause / 1e6);
				state.Report(i, note);
				const BString details = PauseDetails(problems, started, firstRead);
				if (!details.IsEmpty())
					state.Report(i, details);
				BAutolock locker(state.lock);
				state.troubled.insert(i);
			}
			firstRead = false;
			if (status != B_OK && status != B_CANCELED && !hidden) {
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
		if (!job.careful && !direct && !hidden)
			status = CopyAudio(track.path, pending->wav, cancel, progress, &pending->hash);
		const bigtime_t readEnd = system_time();
		readingTime += readEnd - readStart;
		const double gap = lastReadEnd > 0 ? (readStart - lastReadEnd) / 1e6 : -1;
		lastReadEnd = readEnd;
		state.ReadRate(0, false);
		pending->length = trackSize - kWaveHeader;
		if (status == B_OK) {
			TrackLog& log = state.logs[i];
			uint32 crc = 0;
			bool hasCRC = SamplesCRC(pending->wav, crc);
			BAutolock locker(state.lock);
			log.crc = crc;
			log.hasCRC = hasCRC;
			log.waited = waited;
			log.gap = gap;
			log.readTime = (readEnd - readStart) / 1e6;
			log.method = !job.careful ? (direct ? "directly from the drive"
					: "through Haiku's CD file system")
				: pending->uncertain ? "careful, UNCERTAIN (see notes)"
				: "careful, and a second read agreed";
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

		state.Progress(i, STAGE_WAITING, B_TRANSLATE("Waiting"), 0.6f);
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

	// only if it's empty
	for (const Output& output : job.outputs)
		BEntry(WorkingFolder(output).String()).Remove();

	for (const BString& file : { state.cover, state.mp3Cover, state.losslessCover }) {
		if (!file.IsEmpty())
			BEntry(file.String()).Remove();
	}

	BString report;
	if (!WriteRipLogs(job, state.logs, state.reports, startedAt, cancel))
		report << B_TRANSLATE("A rip log couldn't be saved.") << "\n";
	if (state.cover.IsEmpty() && !job.coverPath.IsEmpty())
		report << B_TRANSLATE("The cover image couldn't be used.") << "\n";
	if (workers.empty())
		report << B_TRANSLATE("The encoding threads couldn't be started.") << "\n";
	for (const BString& lines : state.reports)
		report << lines;

	BMessage message(kMsgRipFinished);
	message.AddInt32("ok", state.ok);
	message.AddInt32("failed", state.failed);
	message.AddInt32("skipped", state.skipped);
	message.AddInt32("uncertain", state.uncertain);
	for (int32 index : state.troubled)
		message.AddInt32("troubled", index);
	for (int32 index : state.problems)
		message.AddInt32("problem", index);
	for (const auto& file : state.saved) {
		message.AddString("saved", file.second);
		message.AddInt32("saved format", file.first.second);
	}
	message.AddBool("canceled", cancel);
	message.AddString("report", report);
	message.AddInt64("elapsed", system_time() - started);
	message.AddInt64("reading", readingTime);
	message.AddInt64("encoding", state.encodingTime);
	state.AddSpeeds(message);
	target.SendMessage(&message, (BHandler*)NULL, 2000000);
}
