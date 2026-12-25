#include "Sources.h"

#include <Catalog.h>
#include <Drivers.h>
#include <device/scsi.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <map>
#include <string>

#include "GenreChoice.h"
#include "Process.h"
#include "Version.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Sources"


static const char* kGnudb = "https://gnudb.gnudb.org/~cddb/cddb.cgi";
static const size_t kMostEntries = 5;		// read no more than this per disc


const int32 kSourceOrder[SOURCE_COUNT] = { SOURCE_MUSICBRAINZ, SOURCE_DISCOGS,
	SOURCE_GNUDB, SOURCE_DISC, SOURCE_CDTEXT };


int32
SourceMenuPosition(int32 source)
{
	for (int32 i = 0; i < SOURCE_COUNT; i++) {
		if (kSourceOrder[i] == source)
			return i;
	}
	return 0;
}


const char*
SourceName(int32 source)
{
	switch (source) {
		case SOURCE_MUSICBRAINZ:
			return "MusicBrainz";
		case SOURCE_GNUDB:
			return "gnudb";
		case SOURCE_CDTEXT:
			return "CD-Text";
		case SOURCE_DISCOGS:
			return "Discogs";
		case SOURCE_SAVED:
			return B_TRANSLATE("Your edits (from previous rip)");
		default:
			// what Haiku got from CD-Text, gnudb or an earlier lookup
			return B_TRANSLATE("Haiku (CD-Text or gnudb)");
	}
}


bool
ValidEmail(const BString& email)
{
	int32 at = email.FindFirst('@');
	return at > 0 && email.FindLast('@') == at && email.FindFirst('.', at + 2) > 0
		&& !email.EndsWith(".") && email.FindFirst(' ') < 0;
}


static BString
Escaped(const BString& text)
{
	BString result;
	for (int32 i = 0; i < text.Length(); i++) {
		uint8 c = text[i];
		if (isalnum(c) || c == '.' || c == '-' || c == '_')
			result.Append((char)c, 1);
		else {
			char code[4];
			snprintf(code, sizeof(code), "%%%02X", c);
			result << code;
		}
	}
	return result;
}


// One request. The reply's lines come back without the closing "."
static status_t
Ask(const BString& command, const BString& email, int& code, std::vector<BString>& lines)
{
	int32 at = email.FindFirst('@');
	BString url(kGnudb);
	url << "?cmd=" << command << "&hello=" << Escaped(BString().SetTo(email, at)) << "+"
		<< Escaped(email.String() + at + 1) << "+CDMasher+" << CDMASHER_VERSION << "&proto=6";

	BString body;
	status_t status = RunProcess({ "curl", "--silent", "--fail", "--location", "--max-time",
			"30", "--user-agent", CDMASHER_AGENT, url },
		[&](const void* data, size_t size) {
			body.Append(static_cast<const char*>(data), size);
		}, NULL, NULL);
	if (status != B_OK)
		return B_IO_ERROR;

	lines.clear();
	body.RemoveAll("\r");
	int32 start = 0;
	while (start < body.Length()) {
		int32 end = body.FindFirst('\n', start);
		if (end < 0)
			end = body.Length();
		BString line;
		body.CopyInto(line, start, end - start);
		if (line == ".")
			break;
		lines.push_back(line);
		start = end + 1;
	}
	code = lines.empty() ? 0 : atoi(lines[0].String());
	return code == 0 ? B_BAD_DATA : B_OK;
}


bool
ParseXmcd(const BString& entry, int32 firstTrack, Album& album)
{
	// long values go on over several lines with the same key
	std::map<std::string, BString> values;
	int32 start = 0;
	while (start < entry.Length()) {
		int32 end = entry.FindFirst('\n', start);
		if (end < 0)
			end = entry.Length();
		BString line;
		entry.CopyInto(line, start, end - start);
		start = end + 1;
		int32 equals = line.FindFirst('=');
		if (equals <= 0 || line[0] == '#')
			continue;
		BString value(line.String() + equals + 1);
		value.RemoveAll("\r");
		values[std::string(line.String(), equals)] << value;
	}
	auto get = [&](const BString& key) {
		BString value = values[key.String()];
		value.ReplaceAll("\\n", " ");
		value.ReplaceAll("\\t", " ");
		value.ReplaceAll("\\\\", "\\");
		return PlainPunctuation(value.Trim());
	};
	auto split = [](const BString& text, BString& left, BString& right) {
		int32 slash = text.FindFirst(" / ");
		if (slash < 0)
			return false;
		text.CopyInto(left, 0, slash);
		right = text.String() + slash + 3;
		return true;
	};

	BString title = get("DTITLE");
	if (title.IsEmpty())
		return false;
	if (!split(title, album.artist, album.title))
		album.artist = album.title = title;
	album.compilation = album.artist.ICompare("Various") == 0
		|| album.artist.ICompare("Various Artists") == 0;
	if (album.compilation)
		album.artist = "Various Artists";
	// gnudb's year is often this pressing's, so it isn't taken as the original
	album.releaseDate = get("DYEAR");
	album.year = "";
	BString genre = get("DGENRE");
	if (!genre.IsEmpty())
		ChooseGenre(album, { genre });

	bool any = false;
	for (Track& track : album.tracks) {
		if (track.number < firstTrack)
			continue;
		BString name = get(BString("TTITLE") << track.number - firstTrack);
		if (name.IsEmpty())
			continue;
		any = true;
		track.artist = album.artist;
		BString artist, rest;
		if (album.compilation && split(name, artist, rest)) {
			track.artist = artist;
			name = rest;
		}
		track.title = name;
	}
	return any;
}


status_t
LookUpGnudb(const Disc& disc, const BString& email, std::vector<Album>& matches)
{
	matches.clear();
	if (!ValidEmail(email))
		return B_BAD_VALUE;

	char id[16];
	snprintf(id, sizeof(id), "%08x", (unsigned)disc.cddbID);
	int code;
	std::vector<BString> lines;
	status_t status = Ask(BString("cddb+query+") << id << "+" << disc.cddbQuery, email, code,
		lines);
	if (status != B_OK)
		return status;

	// "200 category id title", or a list after 210 (exact) or 211 (close)
	std::vector<BString> found;
	if (code == 200)
		found.push_back(lines[0].String() + 4);
	else if (code == 210 || code == 211)
		found.assign(lines.begin() + 1, lines.end());
	else
		return code == 202 ? B_ENTRY_NOT_FOUND : B_NOT_ALLOWED;

	// gnudb answers an application it doesn't know with a "match" whose title is the refusal
	for (const BString& line : found) {
		if (line.FindFirst("Unknown application") >= 0 || line.FindFirst(" 500 ") >= 0)
			return B_NOT_ALLOWED;
	}
	for (const BString& line : found) {
		if (matches.size() >= kMostEntries)
			break;
		int32 first = line.FindFirst(' ');
		int32 second = line.FindFirst(' ', first + 1);
		if (first <= 0 || second < 0)
			continue;
		BString category, entryID;
		line.CopyInto(category, 0, first);
		line.CopyInto(entryID, first + 1, second - first - 1);
		std::vector<BString> reply;
		if (Ask(BString("cddb+read+") << Escaped(category) << "+" << Escaped(entryID), email,
				code, reply) != B_OK || code != 210)
			continue;
		BString entry;
		for (size_t i = 1; i < reply.size(); i++)
			entry << reply[i] << "\n";
		Album album = disc.info;
		album.releaseID = "";
		album.hasCover = false;
		if (ParseXmcd(entry, disc.firstTrack, album)) {
			// the ID of a disc with one or two tracks is little but its length in seconds, which
			// many discs share
			album.guess = disc.info.tracks.size() <= 2;
			album.label = BString("gnudb: ") << category;
			matches.push_back(album);
		}
	}
	return matches.empty() ? B_ENTRY_NOT_FOUND : B_OK;
}


// CD-Text is ISO 8859-1 unless it says otherwise
static BString
FromLatin1(const std::string& text)
{
	BString result;
	for (unsigned char c : text) {
		if (c < 0x80)
			result.Append((char)c, 1);
		else {
			char bytes[2] = { (char)(0xc0 | (c >> 6)), (char)(0x80 | (c & 0x3f)) };
			result.Append(bytes, 2);
		}
	}
	return result.Trim();
}


bool
ParseCDText(const uint8* packs, size_t length, Album& album)
{
	enum { kTitle = 0x80, kPerformer = 0x81 };
	std::map<int, BString> titles, performers;
	for (int type : { kTitle, kPerformer }) {
		// one stream of strings, each ending in a zero, for track after track
		std::string stream;
		int track = -1;
		for (size_t at = 0; at + 18 <= length; at += 18) {
			const uint8* pack = packs + at;
			// only the first language, and not two byte text
			if (pack[0] != type || (pack[3] & 0xf0) != 0)
				continue;
			if (track < 0)
				track = pack[1] & 0x7f;
			stream.append(reinterpret_cast<const char*>(pack + 4), 12);
		}
		std::map<int, BString>& list = type == kTitle ? titles : performers;
		BString previous;
		size_t start = 0;
		size_t end;
		while (track >= 0 && track <= 99
			&& (end = stream.find('\0', start)) != std::string::npos) {
			std::string piece = stream.substr(start, end - start);
			// a tab stands for the same as the track before
			BString value = piece == "\t" ? previous : PlainPunctuation(FromLatin1(piece));
			if (!value.IsEmpty())
				list[track] = value;
			previous = value;
			start = end + 1;
			track++;
		}
	}

	bool any = false;
	if (!titles[0].IsEmpty())
		album.title = titles[0];
	if (!performers[0].IsEmpty())
		album.artist = performers[0];
	for (Track& entry : album.tracks) {
		if (entry.number < 1)
			continue;
		if (!titles[entry.number].IsEmpty()) {
			entry.title = titles[entry.number];
			any = true;
		}
		entry.artist = performers[entry.number].IsEmpty() ? album.artist
			: performers[entry.number];
	}
	return any || !titles[0].IsEmpty();
}


BString
ParseBarcode(const uint8* data, size_t length)
{
	// a 4 byte header, the format (2), 3 reserved, a "valid" bit, 13 digits
	if (length < 22 || data[4] != 2 || (data[8] & 0x80) == 0)
		return "";
	BString digits;
	bool any = false;
	for (int i = 9; i < 22; i++) {
		if (!isdigit(data[i]))
			return "";
		any = any || data[i] != '0';
		digits.Append((char)data[i], 1);
	}
	return any ? digits : BString();
}


BString
ReadDiscBarcode(const Disc& disc)
{
	int device = open(disc.device.String(), O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return "";

	uint8 data[24] = {};
	uint8 sense[64];
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command[0] = 0x42;		// READ SUB-CHANNEL
	command.command[2] = 0x40;		// with the subchannel data
	command.command[3] = 2;			// the media catalog number
	command.command[8] = sizeof(data);
	command.command_length = 10;
	command.flags = B_RAW_DEVICE_DATA_IN | B_RAW_DEVICE_REPORT_RESIDUAL
		| B_RAW_DEVICE_SHORT_READ_VALID;
	command.data = data;
	command.data_length = sizeof(data);
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 10000000;
	bool read = ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0
		&& command.scsi_status == 0;
	close(device);
	return read ? ParseBarcode(data, sizeof(data)) : BString();
}


status_t
ReadCDText(const Disc& disc, std::vector<Album>& matches)
{
	matches.clear();
	int device = open(disc.device.String(), O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return errno;

	std::vector<uint8> data(8192, 0);
	uint8 sense[64];
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command[0] = 0x43;		// READ TOC
	command.command[2] = 5;			// format: CD-Text
	command.command[7] = data.size() >> 8;
	command.command[8] = data.size() & 0xff;
	command.command_length = 10;
	command.flags = B_RAW_DEVICE_DATA_IN | B_RAW_DEVICE_REPORT_RESIDUAL
		| B_RAW_DEVICE_SHORT_READ_VALID;
	command.data = data.data();
	command.data_length = data.size();
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 10000000;
	bool read = ioctl(device, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0
		&& command.scsi_status == 0;
	close(device);
	// drives refuse the command for a disc without the text
	if (!read)
		return B_ENTRY_NOT_FOUND;

	// two bytes of length, two reserved, then the packs
	size_t length = std::min((size_t)((data[0] << 8 | data[1]) + 2), data.size());
	Album album = disc.info;
	album.releaseID = "";
	album.releaseDate = "";
	album.year = "";
	album.hasCover = false;
	if (length < 4 + 18 || !ParseCDText(data.data() + 4, length - 4, album))
		return B_ENTRY_NOT_FOUND;
	matches.push_back(album);
	return B_OK;
}
