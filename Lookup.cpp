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
#include <OS.h>
#include <Path.h>

#include <private/shared/Json.h>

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


static status_t
Fetch(const BString& url, const char* output, BString& body, const char* timeout = "30")
{
	std::vector<BString> arguments = { "curl", "--silent", "--location", "--max-time", timeout,
		"--user-agent", kUserAgent, "--write-out", "%{stderr}%{http_code}", url };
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
		if (status == B_OK && code == "200")
			return B_OK;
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
ArtistCredit(const BMessage& message)
{
	BString credit;
	for (const BMessage& part : Array(message, "artist-credit"))
		credit << String(part, "name") << String(part, "joinphrase");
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
		std::vector<BMessage> media = Array(release, "media");
		BMessage medium;
		if (!FindMedium(media, disc, medium))
			continue;
		std::vector<BMessage> tracks = Array(medium, "tracks");
		if (tracks.size() != ListedTracks(disc))
			continue;

		Album album = disc.info;
		album.releaseID = String(release, "id");
		album.title = String(release, "title");
		album.artist = ArtistCredit(release);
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
			track.artist = ArtistCredit(entry);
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
		releases.push_back(album);
	}
	BFormattingConventions conventions;
	BString country;
	if (BLocale::Default()->GetFormattingConventions(&conventions) == B_OK)
		country = conventions.CountryCode();
	RankReleases(releases, country, disc.barcode);
	return releases.empty() ? B_ENTRY_NOT_FOUND : B_OK;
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
		};
		for (size_t i = 0; i < entries.size(); i++)
			fill(tracks[first + i], entries[i]);
		if (first > 0)
			fill(tracks[0], Object(medium, "pregap"));
		return B_OK;
	}
	return B_ENTRY_NOT_FOUND;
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

	path = cache.Path();
	path << "/" << releaseID << ".original";
	if (BEntry(path.String()).Exists())
		return B_OK;

	BString partial(path);
	partial << "." << find_thread(NULL) << ".part";
	BString url("https://coverartarchive.org/release/");
	url << releaseID << "/front";
	BString unused;
	status = Fetch(url, partial.String(), unused, "120");
	if (status == B_OK)
		status = BEntry(partial.String()).Rename(path.String(), true);
	if (status != B_OK)
		BEntry(partial.String()).Remove();
	return status;
}
