#include "AccurateRip.h"

#include <File.h>

#include <string.h>

#include <string>

#include "Process.h"
#include "Version.h"


static const int32 kSectorSamples = 588;


int32
AccurateRipTrackCount(const std::vector<uint32>& offsets, int32 firstTrack)
{
	int32 last = 0;
	for (int32 i = 1; i < (int32)offsets.size(); i++) {
		if (offsets[i] != 0)
			last = i;
	}
	return last >= firstTrack ? last - firstTrack + 1 : 0;
}


status_t
FetchAccurateRip(const std::vector<uint32>& offsets, int32 firstTrack, uint32 cddbID,
	ARDisc& disc)
{
	disc = ARDisc();
	const int32 count = AccurateRipTrackCount(offsets, firstTrack);
	if (count < 1 || count > 99 || offsets[0] == 0)
		return B_BAD_VALUE;

	uint32 id1 = 0;
	uint32 id2 = 0;
	for (int32 i = 0; i <= count; i++) {
		const uint32 frame = i == count ? offsets[0] : offsets[firstTrack + i];
		const uint32 lba = frame >= 150 ? frame - 150 : 0;
		id1 += lba;
		id2 += (lba > 0 ? lba : 1) * (i + 1);
	}

	BString url;
	url.SetToFormat("http://www.accuraterip.com/accuraterip/%x/%x/%x/"
		"dBAR-%03d-%08x-%08x-%08x.bin", (unsigned)(id1 & 0xf), (unsigned)((id1 >> 4) & 0xf),
		(unsigned)((id1 >> 8) & 0xf), (int)count, (unsigned)id1, (unsigned)id2,
		(unsigned)cddbID);

	std::string body;
	BString code;
	BString agent(CDMASHER_AGENT);
	status_t status = RunProcess({ "curl", "--silent", "--location", "--max-time", "20",
		"--user-agent", agent, "--write-out", "%{stderr}%{http_code}", url },
		[&](const void* data, size_t size) { body.append((const char*)data, size); },
		&code, NULL);
	if (status != B_OK) {
		disc.note.SetToFormat("couldn't ask (%s): %s", strerror(status), url.String());
		return status;
	}
	if (code == "404") {
		disc.note.SetToFormat("this disc isn't in the database: %s", url.String());
		return B_OK;
	}
	if (code != "200") {
		disc.note.SetToFormat("the lookup answered %s: %s", code.String(), url.String());
		return B_ERROR;
	}

	disc.tracks.assign(count, std::vector<ARSubmission>());
	const uint8* data = (const uint8*)body.data();
	size_t at = 0;
	auto word = [&](size_t position) {
		return (uint32)data[position] | (uint32)data[position + 1] << 8
			| (uint32)data[position + 2] << 16 | (uint32)data[position + 3] << 24;
	};
	// each response is the disc's header, then a confidence and two checksums per track
	while (at + 13 <= body.size()) {
		const int32 tracks = data[at];
		const bool same = tracks == count && word(at + 1) == id1 && word(at + 5) == id2;
		at += 13;
		if (at + (size_t)tracks * 9 > body.size())
			break;
		for (int32 t = 0; t < tracks; t++, at += 9) {
			if (!same)
				continue;
			ARSubmission submission;
			submission.confidence = data[at];
			submission.crc = word(at + 1);
			disc.tracks[t].push_back(submission);
			disc.found = true;
		}
	}
	return B_OK;
}


bool
AccurateRipChecksums(const BString& wav, bool firstTrack, bool lastTrack, uint32& v1,
	uint32& v2)
{
	BFile file(wav.String(), B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size < 44
		|| file.Seek(44, SEEK_SET) != 44)
		return false;
	const uint64 total = (size - 44) / 4;
	const uint64 first = firstTrack ? 5 * kSectorSamples : 1;
	const uint64 last = lastTrack && total > 5 * kSectorSamples
		? total - 5 * kSectorSamples : total;

	v1 = v2 = 0;
	uint64 position = 0;
	std::vector<uint32> buffer(64 * 1024);
	for (;;) {
		ssize_t bytes = file.Read(buffer.data(), buffer.size() * 4);
		if (bytes < 0)
			return false;
		if (bytes == 0)
			break;
		for (size_t i = 0; i < (size_t)bytes / 4; i++) {
			position++;
			if (position < first || position > last)
				continue;
			const uint64 product = (uint64)buffer[i] * position;
			v1 += (uint32)product;
			v2 += (uint32)(product & 0xffffffff) + (uint32)(product >> 32);
		}
	}
	return true;
}


int32
AccurateRipMatch(const ARDisc& disc, int32 track, uint32 v1, uint32 v2, int32& version)
{
	int32 best = -1;
	if (track < 0 || track >= (int32)disc.tracks.size())
		return -1;
	for (const ARSubmission& submission : disc.tracks[track]) {
		const int32 matched = submission.crc == v2 ? 2 : submission.crc == v1 ? 1 : 0;
		if (matched != 0 && submission.confidence > best) {
			best = submission.confidence;
			version = matched;
		}
	}
	return best;
}
