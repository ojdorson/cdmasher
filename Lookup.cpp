#include "Lookup.h"

#include <Autolock.h>
#include <Directory.h>
#include <Entry.h>
#include <FormattingConventions.h>
#include <Locale.h>
#include <Locker.h>
#include <LocaleRoster.h>
#include <FindDirectory.h>
#include <Message.h>
#include <algorithm>
#include <map>
#include <functional>
#include <string>
#include <dirent.h>
#include <stdarg.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <OS.h>
#include <Path.h>

#include <private/shared/Json.h>

#if __has_include("DiscogsKey.h")
#	include "DiscogsKey.h"
#else
static const char* const kDiscogsKey = "";
static const char* const kDiscogsSecret = "";
#endif
#include "GenreChoice.h"
#include "Suite.h"
#include "Process.h"
#include "Version.h"


// MusicBrainz asks apps to say who to contact; the cover archive is theirs too
static const char* kUserAgent = CDMASHER_AGENT " ( development@thedorsons.com )";
// and asks for no more than one request a second
static const bigtime_t kMusicBrainzGap = 1100000;
static const int kAttempts = 6;


// Holds a MusicBrainz request back until it's been long enough since the last,
// whichever thread made it.
static void
WaitForMusicBrainz()
{
	static BLocker sLock("musicbrainz");
	static bigtime_t sNext = 0;
	BAutolock locker(sLock);
	bigtime_t now = system_time();
	if (now < sNext)
		snooze(sNext - now);
	sNext = system_time() + kMusicBrainzGap;
}


static BLocker sTokenLock("discogs token");
static BString sDiscogsToken;


bool
DiscogsHasOwnKey()
{
	return kDiscogsKey[0] != '\0';
}


bool
DiscogsReady()
{
	BAutolock locker(sTokenLock);
	return !sDiscogsToken.IsEmpty() || kDiscogsKey[0] != '\0';
}


void
SetDiscogsToken(const BString& token)
{
	BAutolock locker(sTokenLock);
	sDiscogsToken = token;
}


// Answers from the services are kept for a day, so asking again (another format, a second try,
// or the Deskbar item having asked as the disc went in) needs no network. Only answers
// that were wanted whole are kept, never failures or pictures.
static const time_t kAnswerLifetime = 24 * 60 * 60;


static bool
AnswerPath(const BString& url, BString& path)
{
	BPath cache;
	if (find_directory(B_USER_CACHE_DIRECTORY, &cache) != B_OK)
		return false;
	cache.Append("CDMasher/answers");
	create_directory(cache.Path(), 0755);
	path = cache.Path();
	path << "/" << (uint64)std::hash<std::string>()(std::string(url.String()));
	return true;
}


static bool
ReadAnswer(const BString& url, BString& body)
{
	BString path;
	struct stat st;
	if (!AnswerPath(url, path) || stat(path.String(), &st) != 0
			|| time(NULL) - st.st_mtime > kAnswerLifetime)
		return false;
	FILE* file = fopen(path.String(), "rb");
	if (file == NULL)
		return false;
	body = "";
	char buffer[16384];
	size_t bytes;
	while ((bytes = fread(buffer, 1, sizeof(buffer), file)) > 0)
		body.Append(buffer, bytes);
	fclose(file);
	// the address comes first, in case two addresses ever share a name
	const int32 line = body.FindFirst('\n');
	if (line < 0 || body.Compare(url.String(), line) != 0 || line != url.Length()) {
		body = "";
		return false;
	}
	body.Remove(0, line + 1);
	return true;
}


// Old answers are of no use, so the first write of a session clears them out.
static void
PruneAnswers(const BString& file)
{
	static bool pruned = false;
	if (pruned)
		return;
	pruned = true;
	BString folder(file);
	folder.Truncate(folder.FindLast('/'));
	DIR* directory = opendir(folder.String());
	if (directory == NULL)
		return;
	while (dirent* entry = readdir(directory)) {
		BString path(folder);
		path << "/" << entry->d_name;
		struct stat st;
		if (stat(path.String(), &st) == 0 && S_ISREG(st.st_mode)
				&& time(NULL) - st.st_mtime > kAnswerLifetime)
			unlink(path.String());
	}
	closedir(directory);
}


static void
WriteAnswer(const BString& url, const BString& body)
{
	BString path;
	if (!AnswerPath(url, path))
		return;
	PruneAnswers(path);
	BString temporary(path);
	temporary << ".part";
	FILE* file = fopen(temporary.String(), "wb");
	if (file == NULL)
		return;
	fwrite(url.String(), 1, url.Length(), file);
	fputc('\n', file);
	fwrite(body.String(), 1, body.Length(), file);
	if (fclose(file) == 0)
		rename(temporary.String(), path.String());
	else
		unlink(temporary.String());
}


static status_t
Fetch(const BString& url, const char* output, BString& body, const char* timeout = "30")
{
	if (output == NULL && ReadAnswer(url, body))
		return B_OK;

	std::vector<BString> arguments = { "curl", "--silent", "--location", "--max-time", timeout,
		"--user-agent", kUserAgent, "--write-out", "%{stderr}%{http_code}", url };
	// Discogs wants its token on pictures too
	if (url.FindFirst("discogs.com") >= 0) {
		BAutolock locker(sTokenLock);
		if (!sDiscogsToken.IsEmpty()) {
			arguments.insert(arguments.begin() + 1, { "--header",
				BString("Authorization: Discogs token=") << sDiscogsToken });
		} else if (kDiscogsKey[0] != '\0') {
			arguments.insert(arguments.begin() + 1, { "--header",
				BString("Authorization: Discogs key=") << kDiscogsKey << ", secret="
					<< kDiscogsSecret });
		}
	}
	if (output != NULL) {
		arguments.push_back("--output");
		arguments.push_back(output);
	}

	for (int attempt = 0; attempt < kAttempts; attempt++) {
		if (url.StartsWith("https://musicbrainz.org/"))
			WaitForMusicBrainz();
		body = "";
		BString code;
		status_t status = RunProcess(arguments, [&](const void* data, size_t size) {
			body.Append((const char*)data, size);
		}, &code, NULL);
		if (status == B_OK && code == "200") {
			if (output == NULL)
				WriteAnswer(url, body);
			return B_OK;
		}
		if (code == "404")
			return B_ENTRY_NOT_FOUND;
		if (code != "503" && code != "429")
			return B_IO_ERROR;
		// the service asks clients to back off
		if (attempt + 1 < kAttempts)
			snooze((attempt + 1) * 2000000LL);
	}
	return B_BUSY;
}


static BString
String(const BMessage& message, const char* name)
{
	BString value;
	message.FindString(name, &value);
	return PlainPunctuation(value);
}


static BMessage
Object(const BMessage& message, const char* name)
{
	BMessage value;
	message.FindMessage(name, &value);
	return value;
}


static std::vector<BMessage>
Array(const BMessage& message, const char* name)
{
	std::vector<BMessage> items;
	BMessage array = Object(message, name);
	for (int32 i = 0;; i++) {
		BString key;
		key << i;
		BMessage item;
		if (array.FindMessage(key.String(), &item) != B_OK)
			break;
		items.push_back(item);
	}
	return items;
}


static BString
ArtistCredit(const BMessage& message, BString* firstID = NULL)
{
	BString credit;
	for (const BMessage& part : Array(message, "artist-credit")) {
		credit << String(part, "name") << String(part, "joinphrase");
		if (firstID != NULL && firstID->IsEmpty())
			*firstID = String(Object(part, "artist"), "id");
	}
	return credit;
}


// MusicBrainz keeps a hidden track apart from the numbered ones, as "pregap".
static size_t
ListedTracks(const Disc& disc)
{
	return disc.info.tracks.size() - (HasHiddenTrack(disc.info.tracks) ? 1 : 0);
}


static bool
FindMedium(const std::vector<BMessage>& media, const Disc& disc, BMessage& found)
{
	for (const BMessage& medium : media) {
		for (const BMessage& entry : Array(medium, "discs")) {
			if (String(entry, "id") == disc.id) {
				found = medium;
				return true;
			}
		}
	}
	// a fuzzy match has no disc ID to go by
	for (const BMessage& medium : media) {
		if (Array(medium, "tracks").size() == ListedTracks(disc)) {
			found = medium;
			return true;
		}
	}
	return false;
}


// One release as an album for this disc. A release the user chose is believed; one found by a
// fuzzy lookup for a disc with very few tracks has to agree in length, and is still a guess.
static bool
AlbumFromRelease(const BMessage& release, const Disc& disc, bool chosen, Album& album)
{
	std::vector<BMessage> media = Array(release, "media");
	BMessage medium;
	std::vector<BMessage> tracks;
	// a disc of one track can be a single track of a longer release, such as a promo of one song
	// from a CD single: a release chosen by hand is taken for its track of about the same length
	bool single = false;
	if (chosen && disc.info.tracks.size() == 1) {
		double best = 8000;
		const double wanted = disc.info.tracks[0].length / 1000.0;
		for (const BMessage& candidate : media) {
			for (const BMessage& entry : Array(candidate, "tracks")) {
				double length = 0;
				if (entry.FindDouble("length", &length) != B_OK || length <= 0)
					continue;
				if (fabs(length - wanted) < best) {
					best = fabs(length - wanted);
					medium = candidate;
					tracks.assign(1, entry);
					single = true;
				}
			}
		}
	}
	if (!single) {
		if (!FindMedium(media, disc, medium))
			return false;
		tracks = Array(medium, "tracks");
		if (tracks.size() != ListedTracks(disc))
			return false;
	}

	bool exact = false;
	for (const BMessage& entry : Array(medium, "discs"))
		exact = exact || String(entry, "id") == disc.id;
	bool guess = false;
	if (!exact && !chosen && disc.info.tracks.size() <= 3) {
		// a close layout isn't enough for a disc with so few tracks: each track has to be about
		// as long as this disc's
		const size_t first = disc.info.tracks.size() - tracks.size();
		for (size_t i = 0; i < tracks.size(); i++) {
			double length = 0;
			if (tracks[i].FindDouble("length", &length) == B_OK && length > 0
					&& fabs(length - disc.info.tracks[first + i].length / 1000.0) > 3000)
				return false;
		}
		guess = true;
	}

	album = disc.info;
	album.guess = guess;
	album.releaseID = String(release, "id");
	album.title = String(release, "title");
	album.artist = ArtistCredit(release, &album.artistID);
	album.releaseDate = String(release, "date");
	album.country = String(release, "country");
	album.barcode = String(release, "barcode");
	album.official = String(release, "status") == "Official";
	album.exactDisc = false;
	for (const BMessage& entry : Array(medium, "discs"))
		album.exactDisc = album.exactDisc || String(entry, "id") == disc.id;

	BMessage group = Object(release, "release-group");
	album.releaseGroupID = String(group, "id");
	BString first = String(group, "first-release-date");
	if (first.Length() >= 4)
		first.CopyInto(album.year, 0, 4);

	std::vector<BMessage> labels = Array(release, "label-info");
	if (!labels.empty()) {
		album.label = String(Object(labels[0], "label"), "name");
		album.catalog = String(labels[0], "catalog-number");
	}

	Object(release, "cover-art-archive").FindBool("front", &album.hasCover);

	double position = 1;
	medium.FindDouble("position", &position);
	album.disc = (int32)position;
	album.discCount = media.size();
	album.compilation = album.artist == "Various Artists";

	const size_t unlisted = album.tracks.size() - tracks.size();
	auto fill = [&](Track& track, const BMessage& entry) {
		track.title = String(entry, "title");
		track.artist = ArtistCredit(entry, &track.artistID);
		track.trackID = String(entry, "id");
		track.recordingID = String(Object(entry, "recording"), "id");
		if (track.artist.IsEmpty())
			track.artist = album.artist;
	};
	for (size_t i = 0; i < tracks.size(); i++)
		fill(album.tracks[unlisted + i], tracks[i]);
	if (unlisted > 0) {
		BMessage pregap = Object(medium, "pregap");
		if (!String(pregap, "title").IsEmpty())
			fill(album.tracks[0], pregap);
		else
			album.tracks[0].artist = album.artist;
	}
	return true;
}


void
RankByDisc(std::vector<Album>& releases, const BString& barcode)
{
	BFormattingConventions conventions;
	BString country;
	if (BLocale::Default()->GetFormattingConventions(&conventions) == B_OK)
		country = conventions.CountryCode();
	RankReleases(releases, country, barcode);
}


status_t
LookUpReleases(const Disc& disc, std::vector<Album>& releases)
{
	BString url("https://musicbrainz.org/ws/2/discid/");
	url << disc.id << "?toc=" << disc.toc
		<< "&fmt=json&inc=artist-credits+recordings+labels+release-groups";

	BString body;
	status_t status = Fetch(url, NULL, body);
	if (status != B_OK)
		return status;

	BMessage reply;
	status = BPrivate::BJson::Parse(body, reply);
	if (status != B_OK)
		return status;

	for (const BMessage& release : Array(reply, "releases")) {
		Album album;
		if (AlbumFromRelease(release, disc, false, album))
			releases.push_back(album);
	}
	RankByDisc(releases, disc.barcode);
	return releases.empty() ? B_ENTRY_NOT_FOUND : B_OK;
}


status_t
LookUpReleaseByID(const Disc& disc, const BString& releaseID, Album& album)
{
	BString url("https://musicbrainz.org/ws/2/release/");
	url << releaseID << "?fmt=json&inc=artist-credits+recordings+labels+release-groups+discids";
	BString body;
	status_t status = Fetch(url, NULL, body);
	if (status != B_OK)
		return status;
	BMessage release;
	status = BPrivate::BJson::Parse(body, release);
	if (status != B_OK)
		return status;
	return AlbumFromRelease(release, disc, true, album) ? B_OK : B_ENTRY_NOT_FOUND;
}


// Composers belong to the works a recording is a performance of.
static BString
Composers(const BMessage& recording)
{
	BString composers;
	BString writers;
	for (const BMessage& performance : Array(recording, "relations")) {
		for (const BMessage& credit : Array(Object(performance, "work"), "relations")) {
			BString type = String(credit, "type");
			BString* list = type == "composer" ? &composers
				: type == "writer" ? &writers : NULL;
			BString name = String(Object(credit, "artist"), "name");
			if (list == NULL || name.IsEmpty())
				continue;
			BString wrapped = BString(", ") << *list << ", ";
			if (wrapped.FindFirst(BString(", ") << name << ", ") >= 0)
				continue;
			if (!list->IsEmpty())
				*list << ", ";
			*list << name;
		}
	}
	return composers.IsEmpty() ? writers : composers;
}


status_t
FetchCredits(const BString& releaseID, int32 disc, std::vector<Track>& tracks)
{
	BString url("https://musicbrainz.org/ws/2/release/");
	url << releaseID << "?fmt=json&inc=recordings+isrcs+artist-rels+work-rels"
		"+recording-level-rels+work-level-rels";

	BString body;
	status_t status = Fetch(url, NULL, body, "60");
	if (status != B_OK)
		return status;
	BMessage reply;
	status = BPrivate::BJson::Parse(body, reply);
	if (status != B_OK)
		return status;

	for (const BMessage& medium : Array(reply, "media")) {
		double position = 0;
		medium.FindDouble("position", &position);
		std::vector<BMessage> entries = Array(medium, "tracks");
		const size_t first = HasHiddenTrack(tracks) ? 1 : 0;
		if ((int32)position != disc || entries.size() != tracks.size() - first)
			continue;
		auto fill = [&](Track& track, const BMessage& entry) {
			BMessage recording = Object(entry, "recording");
			track.composer = Composers(recording);
			track.isrc = String(Object(recording, "isrcs"), "0");
			track.recordingID = String(recording, "id");
			track.trackID = String(entry, "id");
		};
		for (size_t i = 0; i < entries.size(); i++)
			fill(tracks[first + i], entries[i]);
		if (first > 0)
			fill(tracks[0], Object(medium, "pregap"));
		return B_OK;
	}
	return B_ENTRY_NOT_FOUND;
}


static BString
CoverCacheName(const BString& id)
{
	// a web address stands for a cover found elsewhere
	if (!id.StartsWith("http"))
		return id;
	BString name("web-");
	name << (uint64)std::hash<std::string>()(std::string(id.String()));
	return name;
}


status_t
FetchCover(const BString& releaseID, BString& path)
{
	BPath cache;
	status_t status = find_directory(B_USER_CACHE_DIRECTORY, &cache);
	if (status != B_OK)
		return status;
	cache.Append("CDMasher/covers");
	create_directory(cache.Path(), 0755);

	// a picture already in the album folder is used where it is
	if (releaseID.StartsWith("/")) {
		path = releaseID;
		return BEntry(path.String()).Exists() ? B_OK : B_ENTRY_NOT_FOUND;
	}

	path = cache.Path();
	path << "/" << CoverCacheName(releaseID) << ".original";
	if (BEntry(path.String()).Exists())
		return B_OK;

	BString partial(path);
	partial << "." << find_thread(NULL) << ".part";
	BString url;
	if (releaseID.StartsWith("http"))
		url = releaseID;
	else
		url << "https://coverartarchive.org/release/" << releaseID << "/front";
	BString unused;
	status = Fetch(url, partial.String(), unused, "120");
	if (status == B_OK)
		status = BEntry(partial.String()).Rename(path.String(), true);
	if (status != B_OK)
		BEntry(partial.String()).Remove();
	return status;
}


// letters and digits only, lower case, for comparing names loosely
static BString
Loose(const BString& text)
{
	BString result;
	for (int32 i = 0; i < text.Length(); i++) {
		unsigned char c = text[i];
		if (isalnum(c))
			result << (char)tolower(c);
		else if (c >= 0x80)
			result << (char)c;
	}
	return result;
}


// An album's own name: without a parenthesis or bracket, and without what follows a dash, which
// are often a promo's or an edition's notes.
static BString
SimpleTitle(const BString& title)
{
	BString result;
	int32 depth = 0;
	for (int32 i = 0; i < title.Length(); i++) {
		const char c = title[i];
		if (c == '(' || c == '[')
			depth++;
		else if (c == ')' || c == ']')
			depth = std::max<int32>(0, depth - 1);
		else if (depth == 0)
			result << c;
	}
	const int32 dash = result.FindFirst(" - ");
	if (dash >= 3)
		result.Truncate(dash);
	result.Trim();
	return result;
}


static bool
Similar(const BString& found, const BString& wanted)
{
	BString a = Loose(found);
	BString b = Loose(wanted);
	if (a.IsEmpty() || b.IsEmpty())
		return false;
	return a.FindFirst(b) >= 0 || b.FindFirst(a) >= 0;
}


static BString
Encoded(const BString& text)
{
	BString result;
	for (int32 i = 0; i < text.Length(); i++) {
		unsigned char c = text[i];
		if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
			result << (char)c;
		else {
			char hex[4];
			snprintf(hex, sizeof(hex), "%%%02X", c);
			result << hex;
		}
	}
	return result;
}


static BString
Raw(const BMessage& message, const char* name)
{
	BString value;
	message.FindString(name, &value);
	return value;
}


CoverHits
FindCovers(const BString& artist, const BString& album, bool iTunes, bool deezer,
	bool discogs)
{
	CoverHits hits;
	if (album.IsEmpty())
		return hits;
	if (iTunes) {
		BString url("https://itunes.apple.com/search?media=music&entity=album&limit=6&term=");
		url << Encoded(BString(artist) << " " << album);
		BString body;
		BMessage reply;
		if (Fetch(url, NULL, body) == B_OK && BPrivate::BJson::Parse(body, reply) == B_OK) {
			for (const BMessage& result : Array(reply, "results")) {
				BString small = Raw(result, "artworkUrl100");
				if (small.IsEmpty() || !Similar(Raw(result, "collectionName"), album)
						|| !Similar(Raw(result, "artistName"), artist))
					continue;
				// the same picture, as large as the service will give
				small.ReplaceLast("100x100bb", "1200x1200bb");
				hits.itunes.push_back({ small, BString("iTunes: ")
					<< Raw(result, "collectionName") });
			}
		}
	}
	if (deezer) {
		BString query("artist:\"");
		query << artist << "\" album:\"" << album << "\"";
		BString url("https://api.deezer.com/search/album?limit=6&q=");
		url << Encoded(query);
		BString body;
		BMessage reply;
		if (Fetch(url, NULL, body) == B_OK && BPrivate::BJson::Parse(body, reply) == B_OK) {
			for (const BMessage& result : Array(reply, "data")) {
				BString cover = Raw(result, "cover_xl");
				if (cover.IsEmpty() || !Similar(Raw(result, "title"), album)
						|| !Similar(Raw(Object(result, "artist"), "name"), artist))
					continue;
				hits.deezer.push_back({ cover, BString("Deezer: ") << Raw(result, "title") });
			}
		}
	}
	if (discogs && DiscogsReady()) {
		BString url("https://api.discogs.com/database/search?type=release&per_page=6"
			"&artist=");
		url << Encoded(artist) << "&release_title=" << Encoded(album);
		BString body;
		BMessage reply;
		if (Fetch(url, NULL, body) == B_OK && BPrivate::BJson::Parse(body, reply) == B_OK) {
			for (const BMessage& result : Array(reply, "results")) {
				BString cover = Raw(result, "cover_image");
				if (cover.IsEmpty() || cover.FindFirst("spacer.gif") >= 0
						|| !Similar(Raw(result, "title"), album))
					continue;
				BString label("Discogs: ");
				label << Raw(result, "title");
				BString year = Raw(result, "year");
				BString country = Raw(result, "country");
				if (!year.IsEmpty() || !country.IsEmpty()) {
					label << " (" << country << (country.IsEmpty() || year.IsEmpty() ? "" : " ")
						<< year << ")";
				}
				hits.discogs.push_back({ cover, label });
			}
		}
	}
	return hits;
}


// ---- Discogs as a source of album details

static BString
Number(const BMessage& message, const char* name)
{
	BString text;
	int32 small;
	int64 big;
	double real;
	if (message.FindString(name, &text) == B_OK)
		return text;
	if (message.FindInt32(name, &small) == B_OK)
		text << small;
	else if (message.FindInt64(name, &big) == B_OK)
		text << (int64)big;
	else if (message.FindDouble(name, &real) == B_OK)
		text << (int64)real;
	return text;
}


static std::vector<BString>
Strings(const BMessage& message, const char* name)
{
	std::vector<BString> items;
	const BMessage array = Object(message, name);
	for (int32 i = 0;; i++) {
		BString key, item;
		key << i;
		if (array.FindString(key.String(), &item) != B_OK)
			break;
		items.push_back(item);
	}
	return items;
}


// Discogs tells artists of the same name apart as "Name (2)"
static BString
PlainName(BString name)
{
	int32 open = name.FindLast(" (");
	if (open > 0 && name.EndsWith(")")) {
		bool digits = name.Length() - open > 3;
		for (int32 i = open + 2; i < name.Length() - 1; i++)
			digits = digits && isdigit((unsigned char)name[i]);
		if (digits)
			name.Truncate(open);
	}
	if (name.EndsWith("*"))
		name.Truncate(name.Length() - 1);
	return name;
}


static BString
JoinedArtists(const BMessage& message)
{
	BString joined;
	for (const BMessage& artist : Array(message, "artists")) {
		BString name = Raw(artist, "anv");
		if (name.IsEmpty())
			name = PlainName(Raw(artist, "name"));
		BString join = Raw(artist, "join");
		joined << name;
		if (join == ",")
			joined << ", ";
		else if (!join.IsEmpty())
			joined << " " << join << " ";
	}
	return joined;
}


// What counts as a track on a Discogs list: a track, or a heading that has tracks under it (a
// long piece cut into sections on the disc is one track on the CD)
static bool
IsDiscogsTrack(const BMessage& entry)
{
	BString type = Raw(entry, "type_");
	if (type == "track")
		return true;
	return type == "index" && !Array(entry, "sub_tracks").empty();
}


// "3:41", or the sum of the sections' times when the heading has none
static bigtime_t
DiscogsDuration(const BMessage& entry)
{
	auto seconds = [](const BString& duration) {
		int32 colon = duration.FindFirst(':');
		if (colon <= 0)
			return (int32)0;
		return atoi(duration.String()) * 60 + atoi(duration.String() + colon + 1);
	};
	int32 total = seconds(Raw(entry, "duration"));
	if (total == 0) {
		for (const BMessage& part : Array(entry, "sub_tracks"))
			total += seconds(Raw(part, "duration"));
	}
	return (bigtime_t)total * 1000000;
}


static bool
ParseDiscogsRelease(const BMessage& release, int32 trackCount,
	const std::vector<bigtime_t>& lengths, Album& album)
{
	std::vector<BMessage> listed;
	for (const BMessage& entry : Array(release, "tracklist")) {
		if (IsDiscogsTrack(entry))
			listed.push_back(entry);
	}
	if (trackCount == 0)
		return false;
	// a set of discs lists them all together, with positions like "2-5" or "CD2-5": the disc in
	// the drive is the group of the same size whose lengths come nearest
	std::map<int32, std::vector<BMessage> > groups;
	for (const BMessage& entry : listed) {
		const BString position = Raw(entry, "position");
		int32 disc = 1;
		int32 digit = 0;
		while (digit < position.Length() && !isdigit((unsigned char)position[digit]))
			digit++;
		if (digit < position.Length()) {
			int32 end = digit;
			while (end < position.Length() && isdigit((unsigned char)position[end]))
				end++;
			if (end < position.Length() && (position[end] == '-' || position[end] == '.')
					&& end + 1 < position.Length() && isdigit((unsigned char)position[end + 1]))
				disc = atoi(position.String() + digit);
		}
		groups[disc].push_back(entry);
	}
	std::vector<BMessage> entries;
	int32 chosenDisc = 1;
	double best = 1e18;
	for (const auto& group : groups) {
		if ((int32)group.second.size() != trackCount)
			continue;
		double distance = 0;
		for (size_t i = 0; i < group.second.size() && i < lengths.size(); i++) {
			const bigtime_t length = DiscogsDuration(group.second[i]);
			if (length > 0 && lengths[i] > 0)
				distance += fabs((double)(length - lengths[i]));
		}
		if (distance < best) {
			best = distance;
			entries = group.second;
			chosenDisc = group.first;
		}
	}
	if (entries.empty())
		return false;
	album.disc = chosenDisc;
	album.discCount = groups.size();

	album.title = Raw(release, "title");
	album.artist = JoinedArtists(release);
	album.year = Number(release, "year");
	// Discogs writes 0 for a year nobody knows
	if (album.year == "0")
		album.year = "";
	album.releaseDate = Raw(release, "released");
	album.country = Raw(release, "country");
	album.releaseID = BString("discogs:") << Number(release, "id");
	std::vector<BString> genres = Strings(release, "genres");
	std::vector<BString> styles = Strings(release, "styles");
	// the style says more than the broad genre
	std::vector<BString> said = styles;
	said.insert(said.end(), genres.begin(), genres.end());
	if (UseGenreList())
		ChooseGenre(album, said);
	else if (!styles.empty())
		album.genre = styles[0];
	else if (!genres.empty())
		album.genre = genres[0];
	for (const BMessage& label : Array(release, "labels")) {
		album.label = PlainName(Raw(label, "name"));
		album.catalog = Raw(label, "catno");
		break;
	}
	for (const BMessage& identifier : Array(release, "identifiers")) {
		if (Raw(identifier, "type") == "Barcode") {
			BString digits;
			BString value = Raw(identifier, "value");
			for (int32 i = 0; i < value.Length(); i++) {
				if (isdigit((unsigned char)value[i]))
					digits << value[i];
			}
			if (digits.Length() >= 8) {
				album.barcode = digits;
				break;
			}
		}
	}
	album.compilation = album.artist.ICompare("Various") == 0;
	int32 number = 1;
	for (const BMessage& entry : entries) {
		Track track;
		track.number = number++;
		track.title = Raw(entry, "title");
		track.artist = JoinedArtists(entry);
		if (track.artist.IsEmpty())
			track.artist = album.artist;
		track.length = DiscogsDuration(entry);
		// many Discogs listings give no times: the disc itself knows how long its tracks are
		if (track.length <= 0 && lengths.size() == entries.size())
			track.length = lengths[track.number - 1];
		album.tracks.push_back(track);
	}
	return !album.title.IsEmpty();
}


static void
TraceDiscogs(const char* format, ...)
{
	if (getenv("CDMASHER_TRACE") == NULL)
		return;
	FILE* file = fopen("/tmp/cdm-trace.txt", "a");
	if (file == NULL)
		return;
	va_list arguments;
	va_start(arguments, format);
	vfprintf(file, format, arguments);
	va_end(arguments);
	fputc('\n', file);
	fclose(file);
}


status_t
LookUpDiscogs(const BString& artist, const BString& title, const BString& barcode,
	int32 trackCount, const std::vector<bigtime_t>& lengths, std::vector<Album>& matches)
{
	{
		if (!DiscogsReady())
			return B_NOT_ALLOWED;
	}
	std::vector<BString> ids;
	// a barcode of zeros, or one that half of Discogs shares, says nothing about this disc
	auto plausible = [](const BString& code) {
		int32 distinct[10] = {};
		int32 digits = 0;
		for (int32 i = 0; i < code.Length(); i++) {
			if (isdigit((unsigned char)code[i])) {
				distinct[code[i] - '0']++;
				digits++;
			}
		}
		int32 kinds = 0;
		for (int32 count : distinct)
			kinds += count > 0 ? 1 : 0;
		return digits >= 8 && kinds >= 4;
	};
	auto search = [&](const BString& query, int32 mostResults = 100000) {
		BString url("https://api.discogs.com/database/search?type=release&format=CD&per_page=15");
		url << query;
		BString body;
		BMessage reply;
		if (Fetch(url, NULL, body) != B_OK || BPrivate::BJson::Parse(body, reply) != B_OK) {
			TraceDiscogs("discogs: search failed: %s", query.String());
			return false;
		}
		TraceDiscogs("discogs: search %s -> %d bytes: %.160s", query.String(), (int)body.Length(),
			body.String());
		if (atoi(Number(Object(reply, "pagination"), "items").String()) > mostResults) {
			TraceDiscogs("discogs: too many results to mean anything");
			return true;
		}
		for (const BMessage& result : Array(reply, "results")) {
			BString id = Number(result, "id");
			if (!id.IsEmpty() && ids.size() < 12)
				ids.push_back(id);
		}
		return true;
	};
	bool reached = false;
	if (plausible(barcode))
		reached = search(BString("&barcode=") << Encoded(barcode), 40);
	if (ids.empty() && !title.IsEmpty()) {
		reached = search(BString("&artist=") << Encoded(artist) << "&release_title="
			<< Encoded(title)) || reached;
		// MusicBrainz says "The Red Hot Chili Peppers"; Discogs says "Red Hot Chili Peppers"
		if (ids.empty() && artist.IFindFirst("The ") == 0) {
			BString plain(artist);
			plain.Remove(0, 4);
			reached = search(BString("&artist=") << Encoded(plain) << "&release_title="
				<< Encoded(title)) || reached;
		}
		// then a plain search for the words
		if (ids.empty()) {
			reached = search(BString("&q=") << Encoded(BString(artist) << " " << title))
				|| reached;
		}
		// a promo's or a set's title carries more than the album's own name, and the artist may
		// be known by another name there: the plain title, with and without the artist
		BString simple = SimpleTitle(title);
		if (ids.empty() && !simple.IsEmpty() && simple != title) {
			reached = search(BString("&artist=") << Encoded(artist) << "&release_title="
				<< Encoded(simple)) || reached;
			if (ids.empty())
				reached = search(BString("&release_title=") << Encoded(simple)) || reached;
		}
	}
	if (getenv("CDMASHER_TRACE") != NULL) {
		FILE* file = fopen("/tmp/cdm-trace.txt", "a");
		if (file != NULL) {
			fprintf(file, "discogs: reached %d, %d ids, %d tracks, barcode %s\n", reached,
				(int)ids.size(), (int)trackCount, barcode.String());
			fclose(file);
		}
	}
	if (!reached)
		return B_IO_ERROR;

	for (const BString& id : ids) {
		BString url("https://api.discogs.com/releases/");
		url << id;
		BString body;
		BMessage release;
		if (Fetch(url, NULL, body) != B_OK || BPrivate::BJson::Parse(body, release) != B_OK) {
			TraceDiscogs("discogs: release %s could not be fetched", id.String());
			continue;
		}
		Album album;
		int32 listed = 0;
		for (const BMessage& entry : Array(release, "tracklist"))
			listed += IsDiscogsTrack(entry) ? 1 : 0;
		TraceDiscogs("discogs: release %s \"%s\": %d tracks listed, disc has %d", id.String(),
			Raw(release, "title").String(), (int)listed, (int)trackCount);
		if (ParseDiscogsRelease(release, trackCount, lengths, album)) {
			// a barcode match is the same product; a name match needs to look alike
			if (barcode.IsEmpty() || album.barcode != barcode) {
				if (!title.IsEmpty() && !Similar(album.title, title))
					continue;
			}
			album.barcodeMatch = !barcode.IsEmpty() && album.barcode == barcode;
			matches.push_back(album);
		}
		if (matches.size() >= 4)
			break;
	}
	return matches.empty() ? B_ENTRY_NOT_FOUND : B_OK;
}


status_t
SearchDiscogsByName(const BString& artist, const BString& title, std::vector<NameHit>& hits)
{
	hits.clear();
	if (!DiscogsReady())
		return B_NOT_ALLOWED;
	bool reached = false;
	auto search = [&](const BString& query) {
		BString url("https://api.discogs.com/database/search?type=release&format=CD&per_page=15");
		url << query;
		BString body;
		BMessage reply;
		if (Fetch(url, NULL, body) != B_OK || BPrivate::BJson::Parse(body, reply) != B_OK)
			return;
		reached = true;
		for (const BMessage& result : Array(reply, "results")) {
			const BString id = Number(result, "id");
			if (id.IsEmpty())
				continue;
			NameHit hit;
			hit.discogs = true;
			hit.releaseID = BString("discogs:") << id;
			// Discogs gives one line, "Artist - Album"
			BString line = String(result, "title");
			const int32 dash = line.FindFirst(" - ");
			if (dash >= 0) {
				line.CopyInto(hit.artist, 0, dash);
				line.CopyInto(hit.title, dash + 3, line.Length() - dash - 3);
			} else
				hit.title = line;
			hit.date = Number(result, "year");
			hit.country = String(result, "country");
			hits.push_back(hit);
		}
	};
	if (!title.IsEmpty() && !artist.IsEmpty()) {
		search(BString("&artist=") << Encoded(artist) << "&release_title=" << Encoded(title));
		if (hits.empty() && artist.IFindFirst("The ") == 0) {
			BString plain(artist);
			plain.Remove(0, 4);
			search(BString("&artist=") << Encoded(plain) << "&release_title=" << Encoded(title));
		}
	}
	if (hits.empty())
		search(BString("&q=") << Encoded(BString(artist) << " " << title));
	if (hits.empty()) {
		const BString simple = SimpleTitle(title);
		if (!simple.IsEmpty() && simple != title)
			search(BString("&q=") << Encoded(BString(artist) << " " << simple));
	}
	if (!reached)
		return B_IO_ERROR;
	return hits.empty() ? B_ENTRY_NOT_FOUND : B_OK;
}


status_t
LookUpDiscogsByID(const BString& id, int32 trackCount, const std::vector<bigtime_t>& lengths,
	Album& album)
{
	if (!DiscogsReady())
		return B_NOT_ALLOWED;
	BString url("https://api.discogs.com/releases/");
	url << id;
	BString body;
	BMessage release;
	if (Fetch(url, NULL, body) != B_OK)
		return B_IO_ERROR;
	if (BPrivate::BJson::Parse(body, release) != B_OK || Raw(release, "title").IsEmpty())
		return B_ENTRY_NOT_FOUND;
	return ParseDiscogsRelease(release, trackCount, lengths, album) ? B_OK : B_BAD_VALUE;
}


status_t
FindReleasesOfRecording(const BString& recordingID, std::vector<BString>& releases)
{
	releases.clear();
	BString url("https://musicbrainz.org/ws/2/recording/");
	url << recordingID << "?fmt=json&inc=releases";
	BString body;
	status_t status = Fetch(url, NULL, body, "60");
	if (status != B_OK)
		return status;
	BMessage reply;
	status = BPrivate::BJson::Parse(body, reply);
	if (status != B_OK)
		return status;
	for (const BMessage& release : Array(reply, "releases")) {
		BString title = String(release, "title");
		const BString date = String(release, "date");
		if (title.IsEmpty())
			continue;
		if (!date.IsEmpty())
			title << " (" << date.String() << ")";
		// the same album comes up once for each edition
		if (std::find(releases.begin(), releases.end(), title) == releases.end())
			releases.push_back(title);
	}
	return B_OK;
}


bool
CoverPixelSize(const BString& path, int32& width, int32& height)
{
	FILE* file = fopen(path.String(), "rb");
	if (file == NULL)
		return false;
	unsigned char head[24];
	const size_t got = fread(head, 1, sizeof(head), file);
	bool ok = false;
	if (got == sizeof(head) && memcmp(head, "\x89PNG\r\n\x1a\n", 8) == 0) {
		width = (head[16] << 24) | (head[17] << 16) | (head[18] << 8) | head[19];
		height = (head[20] << 24) | (head[21] << 16) | (head[22] << 8) | head[23];
		ok = true;
	} else if (got >= 4 && head[0] == 0xFF && head[1] == 0xD8) {
		// the segments one after another, until the one that says how big the picture is
		fseek(file, 2, SEEK_SET);
		for (int guard = 0; guard < 512 && !ok; guard++) {
			int byte = fgetc(file);
			if (byte == EOF)
				break;
			if (byte != 0xFF)
				continue;
			int marker;
			do {
				marker = fgetc(file);
			} while (marker == 0xFF);
			if (marker == EOF)
				break;
			if (marker == 0xD8 || (marker >= 0xD0 && marker <= 0xD7) || marker == 0x01)
				continue;
			unsigned char size[2];
			if (fread(size, 1, 2, file) != 2)
				break;
			const int length = (size[0] << 8) | size[1];
			if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8
					&& marker != 0xCC) {
				unsigned char data[5];
				if (fread(data, 1, 5, file) != 5)
					break;
				height = (data[1] << 8) | data[2];
				width = (data[3] << 8) | data[4];
				ok = true;
			} else if (length < 2 || fseek(file, length - 2, SEEK_CUR) != 0)
				break;
		}
	}
	fclose(file);
	return ok && width > 0 && height > 0;
}


// One line in a quoted Lucene search, without the characters that would end it.
static BString
Quoted(const BString& text)
{
	BString clean(text);
	clean.RemoveAll("\"");
	clean.ReplaceAll("\\", " ");
	clean.Trim();
	return clean;
}


status_t
SearchByName(const BString& artist, const BString& title, int32 trackCount,
	const std::vector<bigtime_t>& discTracks, std::vector<NameHit>& hits)
{
	hits.clear();
	const BString name = Quoted(artist), words = Quoted(title);
	if (name.IsEmpty() && words.IsEmpty())
		return B_BAD_VALUE;
	// a disc of a few tracks is found by its length, so the recordings are searched: they say
	// how long each is. Longer discs are found as releases, by their track count.
	const bool byRecording = trackCount > 0 && trackCount <= 3;
	BString query;
	if (!words.IsEmpty())
		query << (byRecording ? "recording" : "release") << ":\"" << words << "\"";
	if (!name.IsEmpty())
		query << (query.IsEmpty() ? "" : " AND ") << "artist:\"" << name << "\"";
	BString url("https://musicbrainz.org/ws/2/");
	url << (byRecording ? "recording" : "release") << "/?query=" << Encoded(query)
		<< "&fmt=json&limit=40";
	BString body;
	status_t status = Fetch(url, NULL, body);
	if (status != B_OK)
		return status;
	BMessage reply;
	status = BPrivate::BJson::Parse(body, reply);
	if (status != B_OK)
		return status;

	auto addRelease = [&](const BMessage& release, const BString& recordingCredit,
			double recordingLength) {
		NameHit hit;
		hit.releaseID = String(release, "id");
		hit.title = String(release, "title");
		// what the release says of itself, so a row looks like what is filled in when it is used
		BString credit = ArtistCredit(release);
		hit.artist = credit.IsEmpty() ? recordingCredit : credit;
		double length = recordingLength;
		int32 position = 0;
		for (const BMessage& medium : Array(release, "media")) {
			for (const BMessage& track : Array(medium, "track")) {
				double trackLength = 0;
				track.FindDouble("length", &trackLength);
				if (trackLength > 0 && position == 0) {
					length = trackLength;
					position = atoi(String(track, "number").String());
				}
			}
		}
		hit.date = String(release, "date");
		hit.country = String(release, "country");
		double count = 0;
		for (const BMessage& medium : Array(release, "media")) {
			double tracks = 0;
			medium.FindDouble("track-count", &tracks);
			count += tracks;
		}
		hit.tracks = (int32)count;
		hit.length = (bigtime_t)(length * 1000);
		// within three seconds of the disc's track in that place, or of any of its tracks when
		// the place isn't known
		bool fits = false;
		if (length > 0) {
			for (size_t i = 0; i < discTracks.size(); i++) {
				if (position > 0 && (size_t)position != i + 1)
					continue;
				fits = fits || fabs(length * 1000.0 - (double)discTracks[i]) <= 3000000.0;
			}
		}
		hit.fits = fits;
		hit.sameCount = trackCount > 0 && hit.tracks == trackCount;
		if (!hit.releaseID.IsEmpty())
			hits.push_back(hit);
	};
	if (byRecording) {
		for (const BMessage& recording : Array(reply, "recordings")) {
			double length = 0;
			recording.FindDouble("length", &length);
			const BString who = ArtistCredit(recording);
			for (const BMessage& release : Array(recording, "releases"))
				addRelease(release, who, length);
		}
	} else {
		for (const BMessage& release : Array(reply, "releases"))
			addRelease(release, ArtistCredit(release), 0);
	}
	// those that fit this disc first, then the same track count, then the earliest
	std::stable_sort(hits.begin(), hits.end(), [](const NameHit& a, const NameHit& b) {
		if (a.fits != b.fits)
			return a.fits;
		if (a.sameCount != b.sameCount)
			return a.sameCount;
		return a.date < b.date;
	});
	return hits.empty() ? B_ENTRY_NOT_FOUND : B_OK;
}
