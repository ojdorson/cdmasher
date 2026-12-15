#include "BestDrive.h"

#include <FindDirectory.h>
#include <Path.h>

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <vector>

#include "Reader.h"
#include "Record.h"


namespace {

struct Result {
	BString	drive;
	double	seconds = 0;
	int		failed = 0;
	int		frames = 0;
};


BString
ResultsFile(const BString& discID)
{
	BString path(RecordFolder());
	path << "/" << discID << "/drives.txt";
	return path;
}


std::vector<Result>
LoadResults(const BString& discID)
{
	std::vector<Result> results;
	FILE* file = fopen(ResultsFile(discID).String(), "r");
	if (file == NULL)
		return results;
	char line[512];
	while (fgets(line, sizeof(line), file) != NULL) {
		Result result;
		char name[400];
		if (sscanf(line, "%lf\t%d\t%d\t%399[^\n]", &result.seconds, &result.failed,
				&result.frames, name) == 4) {
			result.drive = name;
			results.push_back(result);
		}
	}
	fclose(file);
	return results;
}


void
SaveResults(const BString& discID, const std::vector<Result>& results)
{
	FILE* file = fopen(ResultsFile(discID).String(), "w");
	if (file == NULL)
		return;
	for (const Result& result : results) {
		fprintf(file, "%.3f\t%d\t%d\t%s\n", result.seconds, result.failed, result.frames,
			result.drive.String());
	}
	fclose(file);
}

}	// namespace


BString
TestTroubleSpots(const BString& device, const BString& drive, const BString& discID,
	bool& tested)
{
	tested = false;
	// the sectors in doubt, as frames of the disc
	std::vector<int32> frames;
	for (const TrackRecord& record : AllRecords()) {
		if (record.discID != discID)
			continue;
		const std::vector<uint32> offsets = FullOffsets(record);
		const int32 index = record.trackNumber - record.firstTrack + 1;
		if (index < 1 || index >= (int32)offsets.size())
			continue;
		for (const auto& doubt : record.state.doubt)
			frames.push_back(offsets[index] + doubt.first);
	}
	if (frames.empty())
		return BString();
	std::sort(frames.begin(), frames.end());

	int fd = open(device.String(), O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return BString("The drive couldn't be opened.");
	// every stretch with a sector either side, one frame at a time so refusals are counted
	Result result;
	result.drive = drive;
	std::vector<uint8> buffer(kCDFrameSize);
	int32 next = -1;
	const bigtime_t began = system_time();
	for (int32 frame : frames) {
		for (int32 f = std::max(frame - 1, next); f <= frame + 1; f++) {
			if (!ReadFrames(fd, f, 1, buffer.data()))
				result.failed++;
			result.frames++;
		}
		next = frame + 2;
	}
	result.seconds = (system_time() - began) / 1000000.0;
	close(fd);

	std::vector<Result> results = LoadResults(discID);
	results.erase(std::remove_if(results.begin(), results.end(),
		[&](const Result& r) { return r.drive == drive; }), results.end());
	results.push_back(result);
	SaveResults(discID, results);
	tested = true;

	// fewest refused frames first, then the quickest
	std::sort(results.begin(), results.end(), [](const Result& a, const Result& b) {
		if (a.failed != b.failed)
			return a.failed < b.failed;
		return a.seconds < b.seconds;
	});
	BString text;
	text.SetToFormat("Read the %d trouble spots on this disc once with this drive.\n\n",
		(int)frames.size());
	int rank = 1;
	for (const Result& r : results) {
		BString line;
		line.SetToFormat("%d. %s: %.1f s, %d of %d frames refused%s\n", rank++,
			r.drive.String(), r.seconds, r.failed, r.frames,
			r.drive == drive ? "  (just now)" : "");
		text << line;
	}
	if (results.size() < 2)
		text << "\nPut this disc in another drive and test again to compare.";
	else
		text << "\nThe first is the drive to use for this disc's Recover.";
	return text;
}
