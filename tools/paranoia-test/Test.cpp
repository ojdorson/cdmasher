// usage: paranoia-test faults | careful | drive | clean [seconds] | damaged [last tracks]
//
// faults: real audio from the disc is held in memory and served through a fake
// drive that introduces known errors, so results can be checked exactly.
// clean: paranoia reads from the real drive, compared with a plain direct read.

#include "CarefulReader.h"
#include "ParanoiaDrive.h"

#include <Entry.h>
#include <device/scsi.h>

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <functional>
#include <random>
#include <set>

#include "Disc.h"

extern "C" {
// the C header has a member named "private"
#define private privateData
#include "../../cdparanoia/interface/cdda_interface.h"
#undef private
typedef void cdrom_paranoia_t;
#define cdrom_paranoia cdrom_paranoia_t
#define CDP_COMPILE
#include "../../cdparanoia/paranoia/cdda_paranoia.h"
#undef cdrom_paranoia
}


static const int kRetries = 20;


class DriveSource : public AudioSource {
public:
	DriveSource(const char* path)
		:
		fDevice(open(path, O_RDONLY | O_CLOEXEC)),
		fLast(0)
	{
	}

	~DriveSource()
	{
		close(fDevice);
	}

	virtual long Read(int16* buffer, long sector, long count)
	{
		int32 frame = sector + 150;
		scsi_read_cd request;
		memset(&request, 0, sizeof(request));
		request.start_m = frame / 4500;
		request.start_s = (frame / 75) % 60;
		request.start_f = frame % 75;
		request.length_s = count / 75;
		request.length_f = count % 75;
		request.buffer_length = count * 2352;
		request.buffer = reinterpret_cast<char*>(buffer);
		bigtime_t start = system_time();
		int result = ioctl(fDevice, B_SCSI_READ_CD, &request, sizeof(request));
		fLast = (system_time() - start) / 1000;
		return result == 0 ? count : -1;
	}

	virtual int LastMilliseconds() const
	{
		return fLast;
	}

private:
	int		fDevice;
	int		fLast;
};


enum Fault {
	FAULT_NONE,
	FAULT_JITTER,		// reads start a few samples early or late
	FAULT_GARBLE,		// some reads have a damaged patch, different each time
	FAULT_DROP,			// some reads lose a few samples
	FAULT_ERRORS,		// some reads fail, and succeed if tried again
	FAULT_UNREADABLE,	// one sector always fails
	FAULT_NOISE,		// one patch reads differently every time
	FAULT_SAME_WRONG,	// one patch is wrong the same way every time
	FAULT_CACHED		// bad data that rereading keeps returning
};


static const long kBadSector = 900;
static const long kBadValue = kBadSector * kSectorValues + 200;
static const int kBadLength = 400;


class FakeSource : public AudioSource {
public:
	FakeSource(const std::vector<int16>& disc, Fault fault, uint32 seed)
		:
		fDisc(disc),
		fFault(fault),
		fRandom(seed),
		reads(0),
		injected(0)
	{
	}

	virtual long Read(int16* buffer, long sector, long count)
	{
		reads++;
		long sectors = fDisc.size() / kSectorValues;
		if (sector < 0 || sector >= sectors) {
			errno = EIO;
			return -1;
		}
		count = std::min(count, sectors - sector);
		long values = count * kSectorValues;
		long start = sector * kSectorValues;
		auto chance = [&](int percent) { return (int)(fRandom() % 100) < percent; };
		auto value = [&](long at) -> int16 {
			return at >= 0 && at < (long)fDisc.size() ? fDisc[at] : 0;
		};

		if (fFault == FAULT_ERRORS && chance(5)) {
			injected++;
			errno = EIO;
			return -1;
		}
		if (fFault == FAULT_UNREADABLE && sector <= kBadSector && kBadSector < sector + count) {
			injected++;
			errno = EIO;
			return -1;
		}

		long shift = 0;
		if (fFault == FAULT_JITTER && chance(60)) {
			// whole stereo samples
			shift = ((long)(fRandom() % 41) - 20) * 2;
			injected++;
		}
		for (long i = 0; i < values; i++)
			buffer[i] = value(start + shift + i);

		if (fFault == FAULT_GARBLE && chance(6)) {
			long at = fRandom() % (values - 300);
			for (int i = 0; i < 300; i++)
				buffer[at + i] = (int16)fRandom();
			injected++;
		}
		if (fFault == FAULT_DROP && chance(6)) {
			long at = (fRandom() % (values - 64)) & ~1;
			for (long i = at; i < values; i++)
				buffer[i] = value(start + i + 16);
			injected++;
		}
		if (fFault == FAULT_NOISE || fFault == FAULT_SAME_WRONG
			|| (fFault == FAULT_CACHED)) {
			for (long i = 0; i < kBadLength; i++) {
				long at = kBadValue + i - start;
				if (at < 0 || at >= values)
					continue;
				if (fFault == FAULT_NOISE)
					buffer[at] = (int16)fRandom();
				else
					buffer[at] ^= 0x1555;
				if (i == 0)
					injected++;
			}
		}
		return count;
	}

	virtual int LastMilliseconds() const
	{
		return 100;
	}

private:
	const std::vector<int16>&	fDisc;
	Fault						fFault;
	std::mt19937				fRandom;

public:
	int							reads;
	int							injected;
};


static long sCallbacks[16];
static std::atomic<bool> sCancel(false);
static bigtime_t sDeadline;


static std::set<long> sSkipped;		// sectors, counted from the start of the audio


static void
Watch(long position, int what)
{
	if (what == PARANOIA_CB_SKIP)
		sSkipped.insert(position / 1176);
	if (what >= 0 && what < 16)
		sCallbacks[what]++;
	if (system_time() > sDeadline)
		sCancel = true;
}


// Reads count sectors through paranoia. Returns the sectors it delivered.
static long
ParanoiaRead(AudioSource& source, const AudioLayout& layout, long first, long count,
	std::vector<int16>& out, bigtime_t limit)
{
	memset(sCallbacks, 0, sizeof(sCallbacks));
	sDeadline = system_time() + limit;
	cdrom_drive* drive = OpenParanoiaDrive(source, layout, sCancel);
	cdrom_paranoia_t* paranoia = paranoia_init(drive);
	// NEVERSKIP would retry a bad sector for ever; skips are counted and failed
	paranoia_modeset(paranoia, PARANOIA_MODE_FULL ^ PARANOIA_MODE_NEVERSKIP);
	paranoia_seek(paranoia, first, SEEK_SET);
	out.clear();
	long done = 0;
	for (; done < count && !sCancel; done++) {
		int16* sector = paranoia_read_limited(paranoia, Watch, kRetries);
		if (sector == NULL)
			break;
		out.insert(out.end(), sector, sector + kSectorValues);
	}
	paranoia_free(paranoia);
	CloseParanoiaDrive(drive);
	return done;
}


static long
Differences(const std::vector<int16>& out, const std::vector<int16>& reference, long offset)
{
	long differences = 0;
	for (size_t i = 0; i < out.size(); i++) {
		long at = offset + (long)i;
		if (at < 0 || at >= (long)reference.size() || out[i] != reference[at])
			differences++;
	}
	return differences;
}


static void
PrintEvents()
{
	static const char* kNames[] = { NULL, NULL, "edge", "atom", NULL, NULL, "SKIP",
		"drift", NULL, NULL, "dropped", "duplicated", "READERR", "cache" };
	for (int i = 0; i < 14; i++) {
		if (kNames[i] != NULL && sCallbacks[i] > 0)
			printf(" %s=%ld", kNames[i], sCallbacks[i]);
	}
}


static bool
LoadDisc(const Disc& disc, long first, long count, std::vector<int16>& audio)
{
	DriveSource drive(disc.device);
	audio.assign(count * kSectorValues, 0);
	for (long done = 0; done < count;) {
		long step = std::min(27L, count - done);
		if (drive.Read(&audio[done * kSectorValues], first + done, step) != step)
			return false;
		done += step;
	}
	return true;
}


static int
RunFaults(const Disc& disc)
{
	// 40 seconds of real audio from the second track form a one-track disc
	const long kDiscSectors = 3000, kFirst = 300, kCount = 1200;
	std::vector<int16> reference;
	if (!LoadDisc(disc, disc.info.tracks[1].startFrame - 150, kDiscSectors, reference)) {
		puts("couldn't load reference audio");
		return 1;
	}
	AudioLayout layout;
	layout.trackStarts = { 0 };
	layout.end = kDiscSectors;

	const struct { Fault fault; const char* name; const char* expect; } kCases[] = {
		{ FAULT_NONE, "no faults", "exact" },
		{ FAULT_JITTER, "jitter", "exact" },
		{ FAULT_GARBLE, "changing damage", "exact" },
		{ FAULT_DROP, "dropped samples", "exact" },
		{ FAULT_ERRORS, "passing read errors", "exact" },
		{ FAULT_UNREADABLE, "unreadable sector", "flagged" },
		{ FAULT_NOISE, "always-changing patch", "flagged" },
		{ FAULT_SAME_WRONG, "same wrong every time", "undetectable" },
		{ FAULT_CACHED, "cached bad data", "undetectable" }
	};

	for (const auto& test : kCases) {
		int exact = 0, flaggedWrong = 0, silentWrong = 0, plainWrong = 0, runs = 3;
		printf("%-24s", test.name);
		long events[16] = {};
		long worst = 0, injected = 0;
		bool timedOut = false;
		bigtime_t began = system_time();
		for (int run = 0; run < runs; run++) {
			sCancel = false;
			FakeSource plain(reference, test.fault, 1000 + run);
			std::vector<int16> once(kCount * kSectorValues);
			for (long done = 0; done < kCount; done += 27) {
				long step = std::min(27L, kCount - done);
				if (plain.Read(&once[done * kSectorValues], kFirst + done, step) < step)
					memset(&once[done * kSectorValues], 0, step * 2352);
			}
			if (Differences(once, reference, kFirst * kSectorValues) > 0)
				plainWrong++;

			FakeSource source(reference, test.fault, 7000 + run);
			std::vector<int16> out;
			long got = ParanoiaRead(source, layout, kFirst, kCount, out, 90000000);
			timedOut = timedOut || sCancel;
			injected += source.injected;
			long wrong = Differences(out, reference, kFirst * kSectorValues);
			if (got < kCount)
				wrong += (kCount - got) * kSectorValues;
			worst = std::max(worst, wrong);
			bool flagged = sCallbacks[PARANOIA_CB_SKIP] > 0 || got < kCount;
			if (wrong > 0 && !flagged && got == kCount) {
				// is it the right audio, only moved by a constant amount?
				long shift = 0;
				for (long samples = -40; samples <= 40 && shift == 0; samples++) {
					if (samples != 0 && Differences(out, reference,
							kFirst * kSectorValues + samples * 2) == 0)
						shift = samples;
				}
				if (shift != 0)
					printf(" [run %d: all audio right but moved %+ld samples]", run + 1, shift);
				else
					printf(" [run %d: not explained by a constant shift]", run + 1);
			}
			if (wrong == 0)
				exact++;
			else if (flagged)
				flaggedWrong++;
			else
				silentWrong++;
			for (int i = 0; i < 16; i++)
				events[i] += sCallbacks[i];
		}
		memcpy(sCallbacks, events, sizeof(events));
		printf(" plain read wrong %d/3 | paranoia exact %d, wrong+flagged %d, wrong+SILENT %d"
			" | worst %ld values | faults %ld | %.1fs%s |", plainWrong, exact, flaggedWrong,
			silentWrong, worst, injected, (system_time() - began) / 1e6,
			timedOut ? " TIMEOUT" : "");
		PrintEvents();
		printf("  [expected %s]\n", test.expect);
		fflush(stdout);
	}

	// stopping while paranoia is struggling with a bad sector
	sCancel = false;
	FakeSource source(reference, FAULT_UNREADABLE, 1);
	static bigtime_t sCancelledAt;
	thread_id canceller = spawn_thread([](void*) -> int32 {
			snooze(30000);
			sCancelledAt = system_time();
			sCancel = true;
			return 0;
		}, "cancel", B_URGENT_DISPLAY_PRIORITY, NULL);
	resume_thread(canceller);
	std::vector<int16> out;
	long got = ParanoiaRead(source, layout, kFirst, kCount, out, 90000000);
	bigtime_t ended = system_time();
	status_t result;
	wait_for_thread(canceller, &result);
	printf("stop: delivered %ld of %ld sectors, returned %.3f s after stop\n", got, kCount,
		(ended - sCancelledAt) / 1e6);
	return 0;
}


// ---- the app's careful reader ------------------------------------------------

// Runs CarefulReadSectors() against known faults and judges what it claims.
static int
RunCareful(const Disc& disc)
{
	const long kDiscSectors = 3000, kFirst = 300, kCount = 600;
	std::vector<int16> reference;
	if (!LoadDisc(disc, disc.info.tracks[1].startFrame - 150, kDiscSectors, reference)) {
		puts("couldn't load reference audio");
		return 1;
	}
	// the same audio with silence at both ends of the track, and nothing but silence
	std::vector<int16> edges = reference;
	std::fill(edges.begin() + kFirst * kSectorValues,
		edges.begin() + (kFirst + 150) * kSectorValues, 0);
	std::fill(edges.begin() + (kFirst + kCount - 150) * kSectorValues,
		edges.begin() + (kFirst + kCount) * kSectorValues, 0);
	std::vector<int16> silence(reference.size(), 0);

	AudioLayout layout;
	layout.trackStarts = { 0 };
	layout.end = kDiscSectors;
	const struct {
		const char* name; const std::vector<int16>* audio; Fault fault; long first; int runs;
	} kCases[] = {
		{ "no faults", &reference, FAULT_NONE, kFirst, 5 },
		{ "jitter", &reference, FAULT_JITTER, kFirst, 60 },
		{ "jitter, silent edges", &edges, FAULT_JITTER, kFirst, 40 },
		{ "all silence", &silence, FAULT_NONE, kFirst, 3 },
		{ "start of the disc", &reference, FAULT_NONE, 0, 3 },
		{ "end of the disc", &reference, FAULT_NONE, kDiscSectors - kCount, 3 },
		{ "changing damage", &reference, FAULT_GARBLE, kFirst, 10 },
		{ "dropped samples", &reference, FAULT_DROP, kFirst, 10 },
		{ "passing read errors", &reference, FAULT_ERRORS, kFirst, 10 },
		{ "unreadable sector", &reference, FAULT_UNREADABLE, kFirst, 3 },
		{ "always-changing patch", &reference, FAULT_NOISE, kFirst, 3 },
		{ "same wrong every time", &reference, FAULT_SAME_WRONG, kFirst, 3 }
	};
	for (const auto& test : kCases) {
		int right = 0, flagged = 0, silentWrong = 0, moved = 0;
		for (int run = 0; run < test.runs; run++) {
			std::atomic<bool> cancel(false);
			FakeSource source(*test.audio, test.fault, 7000 + run);
			std::vector<int16> out;
			CarefulResult result;
			// the damaged cases must take in the bad sector
			long count = test.fault >= FAULT_UNREADABLE && test.fault <= FAULT_SAME_WRONG
				? 800 : kCount;
			status_t status = CarefulReadSectors(source, layout, test.first, count, out,
				cancel, [](float, CarefulStage) {}, result);
			if (status != B_OK || !result.Certain())
				flagged++;
			else if (Differences(out, *test.audio, test.first * kSectorValues) > 0)
				silentWrong++;
			else {
				right++;
				moved += result.shift != 0;
			}
		}
		printf("%-24s %2d runs | passed and right %2d (moved back %2d) | flagged %2d | "
			"passed but WRONG %d\n", test.name, test.runs, right, moved, flagged,
			silentWrong);
		fflush(stdout);
	}

	std::atomic<bool> cancel(false);
	FakeSource source(reference, FAULT_UNREADABLE, 1);
	std::vector<int16> out;
	CarefulResult result;
	thread_id canceller = spawn_thread([](void* flag) -> int32 {
			snooze(30000);
			*static_cast<std::atomic<bool>*>(flag) = true;
			return 0;
		}, "cancel", B_URGENT_DISPLAY_PRIORITY, &cancel);
	resume_thread(canceller);
	status_t status = CarefulReadSectors(source, layout, kFirst, 1200, out, cancel,
		[](float, CarefulStage) {}, result);
	status_t ignored;
	wait_for_thread(canceller, &ignored);
	printf("stop: %s\n", status == B_CANCELED ? "canceled" : strerror(status));
	return 0;
}


// ---- the real drive ---------------------------------------------------------

static AudioLayout
DiscLayout(const Disc& disc)
{
	AudioLayout layout;
	for (const Track& track : disc.info.tracks)
		layout.trackStarts.push_back(track.startFrame - 150);
	off_t size = 0;
	BEntry(disc.info.tracks.back().path.String()).GetSize(&size);
	layout.end = layout.trackStarts.back() + (size - 44) / 2352;
	return layout;
}


// Does the drive put the same audio at the same position every time?
static void
RunPosition(const Disc& disc)
{
	AudioLayout layout = DiscLayout(disc);
	DriveSource drive(disc.device);
	std::vector<int16> scratch(27 * kSectorValues);
	puts("-- real drive: separate reads of one position, with a seek away between them");
	for (int percent : { 5, 35, 65, 95 }) {
		long sector = layout.end * percent / 100 - 40;
		std::set<std::vector<int16>> versions;
		int failed = 0;
		const int kTrials = 24;
		for (int trial = 0; trial < kTrials; trial++) {
			long away = (sector + layout.end / 2) % (layout.end - 100);
			drive.Read(scratch.data(), away, 27);
			long early = trial % 6;
			std::vector<int16> data((early + 4) * kSectorValues);
			if (drive.Read(data.data(), sector - early, early + 4) != early + 4) {
				failed++;
				continue;
			}
			versions.insert(std::vector<int16>(data.begin() + early * kSectorValues,
				data.end()));
		}
		printf("at %2d%%: %d reads, distinct results %zu, failed %d\n", percent, kTrials,
			versions.size(), failed);
		fflush(stdout);
	}
}


static double
Median(std::vector<double> values)
{
	std::sort(values.begin(), values.end());
	return values.empty() ? 0 : values[values.size() / 2];
}


// How soon is a second read of the same audio served from the drive's memory,
// and what has to happen in between for it to come from the disc again?
static void
RunCache(const Disc& disc)
{
	AudioLayout layout = DiscLayout(disc);
	DriveSource drive(disc.device);
	std::vector<int16> buffer(27 * kSectorValues), scratch(27 * kSectorValues);
	auto timed = [&](long sector, std::vector<int16>& into) {
		bigtime_t start = system_time();
		drive.Read(into.data(), sector, 27);
		return (system_time() - start) / 1000.0;
	};

	const struct { const char* name; long elsewhere; bool far; } kMethods[] = {
		{ "read it again at once", 0, false },
		{ "one distant read between", 27, true },
		{ "read 270 sectors far away between", 270, true },
		{ "read 1200 sectors far away between", 1200, true },
		{ "read on 270 sectors further", 270, false },
		{ "read on 1200 sectors further", 1200, false }
	};
	puts("-- real drive: time to reread 27 sectors (from disc takes tens of ms;"
		" from memory only a few)");
	const int kTrials = 8;
	int spot = 0;
	for (const auto& method : kMethods) {
		std::vector<double> times;
		int fast = 0;
		for (int trial = 0; trial < kTrials; trial++, spot++) {
			long sector = 3000 + (spot * 4111L) % (layout.end / 2);
			// reach the spot the way a sequential rip would
			for (long lead = 5; lead > 0; lead--)
				timed(sector - lead * 27, scratch);
			timed(sector, buffer);
			if (method.elsewhere > 0) {
				long from = method.far ? sector + layout.end * 2 / 5 : sector + 27;
				for (long done = 0; done < method.elsewhere; done += 27)
					timed(from + done, scratch);
			}
			double took = timed(sector, scratch);
			times.push_back(took);
			if (took < 8)
				fast++;
		}
		printf("%-36s median %6.1f ms, quickest %6.1f ms | from memory %d of %d\n",
			method.name, Median(times), *std::min_element(times.begin(), times.end()),
			fast, kTrials);
		fflush(stdout);
	}
}


// Watches what paranoia itself asks the drive for, and which rereads come back
// too quickly to have touched the disc.
class WatchedSource : public DriveSource {
public:
	WatchedSource(const char* path)
		:
		DriveSource(path)
	{
	}

	virtual long Read(int16* buffer, long sector, long count)
	{
		bool repeat = true;
		for (long i = sector; i < sector + count; i++)
			repeat = repeat && seen.count(i) > 0;
		bigtime_t start = system_time();
		long result = DriveSource::Read(buffer, sector, count);
		double took = (system_time() - start) / 1000.0;
		requests++;
		asked += count;
		for (long i = sector; i < sector + count; i++)
			seen.insert(i);
		if (repeat) {
			repeats++;
			if (took < count * 0.3)
				quickRepeats++;
		}
		return result;
	}

	std::set<long>	seen;
	long			requests = 0, asked = 0, repeats = 0, quickRepeats = 0;
};


static void
RunWatched(const Disc& disc)
{
	AudioLayout layout = DiscLayout(disc);
	WatchedSource source(disc.device);
	long first = layout.end * 42 / 100;
	std::vector<int16> out;
	sCancel = false;
	long got = ParanoiaRead(source, layout, first, 1500, out, 150000000);
	printf("-- paranoia's own requests over %ld sectors: %ld requests, %.2f sectors read "
		"per sector wanted\n   requests wholly for audio already read: %ld, of which too quick "
		"to have come from the disc: %ld |", got, source.requests,
		(double)source.asked / got, source.repeats, source.quickRepeats);
	PrintEvents();
	printf("\n");

	// Stop during a real read
	sCancel = false;
	DriveSource drive(disc.device);
	static bigtime_t sStoppedAt;
	thread_id canceller = spawn_thread([](void*) -> int32 {
			snooze(4000000);
			sStoppedAt = system_time();
			sCancel = true;
			return 0;
		}, "cancel", B_URGENT_DISPLAY_PRIORITY, NULL);
	resume_thread(canceller);
	got = ParanoiaRead(drive, layout, layout.end * 70 / 100, 1500, out, 150000000);
	bigtime_t ended = system_time();
	status_t status;
	wait_for_thread(canceller, &status);
	printf("-- stop on the real drive: delivered %ld of 1500 sectors, returned %.2f s after "
		"stop\n", got, (ended - sStoppedAt) / 1e6);
}


static int
RunClean(const Disc& disc, int seconds)
{
	AudioLayout layout;
	for (const Track& track : disc.info.tracks)
		layout.trackStarts.push_back(track.startFrame - 150);
	off_t size = 0;
	BEntry(disc.info.tracks.back().path.String()).GetSize(&size);
	layout.end = layout.trackStarts.back() + (size - 44) / 2352;

	// sections near the start, middle and end of the disc, not read before
	for (int percent : { 15, 55, 88 }) {
		long first = layout.end * percent / 100;
		long count = seconds * 75;
		std::vector<int16> out;
		sCancel = false;
		DriveSource source(disc.device);
		bigtime_t began = system_time();
		long got = ParanoiaRead(source, layout, first, count, out, 150000000);
		double paranoiaTime = (system_time() - began) / 1e6;

		std::vector<int16> direct;
		began = system_time();
		if (!LoadDisc(disc, first, count, direct)) {
			puts("direct read failed");
			return 1;
		}
		double directTime = (system_time() - began) / 1e6;
		long wrong = Differences(out, direct, 0);
		printf("at %2d%%: %ld/%ld sectors | paranoia %.1fs (%.1fx) | direct %.1fs | "
			"values differing %ld", percent, got, count, paranoiaTime,
			seconds / paranoiaTime, directTime, wrong);
		if (wrong > 0) {
			// paranoia can't know absolute position; see if it is only shifted
			for (long shift = -2352; shift <= 2352; shift += 2) {
				std::vector<int16> middle(out.begin() + 20000,
					out.begin() + std::min((size_t)60000, out.size()));
				if (Differences(middle, direct, 20000 + shift) == 0) {
					printf(" (matches when shifted %ld samples)", shift / 2);
					break;
				}
			}
		}
		PrintEvents();
		printf("\n");
		fflush(stdout);
	}
	return 0;
}


// ---- a damaged disc ----------------------------------------------------------

struct Pass {
	std::vector<int16>	audio;
	std::set<long>		failed;		// sectors no direct read could get
	std::set<long>		stalled;	// where reads took a second or more
	long				retries = 0;
	long				slow = 0;
	double				longest = 0;
	double				seconds = 0;
};


static Pass
DirectPass(DriveSource& drive, long first, long count)
{
	Pass pass;
	pass.audio.assign(count * kSectorValues, 0);
	bigtime_t began = system_time();
	auto read = [&](long at, long sectors) {
		bigtime_t start = system_time();
		bool ok = drive.Read(&pass.audio[at * kSectorValues], first + at, sectors) == sectors;
		double took = (system_time() - start) / 1e6;
		if (took >= 1) {
			pass.slow++;
			pass.stalled.insert(at);
		}
		pass.longest = std::max(pass.longest, took);
		return ok;
	};
	for (long done = 0; done < count; done += 27) {
		long step = std::min(27L, count - done);
		bool ok = read(done, step);
		for (int retry = 0; !ok && retry < 3; retry++) {
			pass.retries++;
			ok = read(done, step);
		}
		for (long at = done; !ok && at < done + step; at++) {
			bool one = false;
			for (int retry = 0; !one && retry < 8; retry++) {
				pass.retries++;
				one = read(at, 1);
			}
			if (!one) {
				pass.failed.insert(at);
				memset(&pass.audio[at * kSectorValues], 0, kSectorValues * 2);
			}
		}
	}
	pass.seconds = (system_time() - began) / 1e6;
	return pass;
}


static std::set<long>
DifferentSectors(const std::vector<int16>& a, const std::vector<int16>& b)
{
	std::set<long> sectors;
	for (size_t i = 0; i < std::min(a.size(), b.size()); i++) {
		if (a[i] != b[i]) {
			sectors.insert(i / kSectorValues);
			i = (i / kSectorValues + 1) * kSectorValues - 1;
		}
	}
	return sectors;
}


// sector numbers within a track, as times
static void
PrintPlaces(const char* what, const std::set<long>& sectors)
{
	printf("    %s: %zu sectors", what, sectors.size());
	int shown = 0;
	for (auto it = sectors.begin(); it != sectors.end() && shown < 8; shown++) {
		long from = *it, to = from;
		while (++it != sectors.end() && *it <= to + 75)
			to = *it;
		printf("%s %ld:%04.1f-%ld:%04.1f", shown == 0 ? " at" : ",", from / 4500,
			(from % 4500) / 75.0, to / 4500, (to % 4500) / 75.0);
	}
	printf("\n");
}


static int
RunDamaged(const Disc& disc, int tracks)
{
	AudioLayout layout = DiscLayout(disc);
	DriveSource drive(disc.device);
	int total = disc.info.tracks.size();
	int from = std::max(0, total - tracks);
	std::vector<Pass> a, b;
	auto range = [&](int index, long& first, long& count) {
		first = disc.info.tracks[index].startFrame - 150;
		count = disc.info.tracks[index].frames;
	};
	for (int pass = 0; pass < 2; pass++) {
		for (int i = from; i < total; i++) {
			long first, count;
			range(i, first, count);
			Pass result = DirectPass(drive, first, count);
			printf("direct %c track %d (%.1f min): %.0fs (%.1fx), retries %ld, unreadable %zu, "
				"reads over 1 s %ld, longest %.1fs\n", 'A' + pass,
				(int)disc.info.tracks[i].number, count / 4500.0, result.seconds,
				count / 75.0 / result.seconds, result.retries, result.failed.size(),
				result.slow, result.longest);
			if (!result.failed.empty())
				PrintPlaces("unreadable", result.failed);
			if (!result.stalled.empty())
				PrintPlaces("slow reads start", result.stalled);
			fflush(stdout);
			(pass == 0 ? a : b).push_back(std::move(result));
		}
	}
	for (int i = from; i < total; i++) {
		std::set<long> differing = DifferentSectors(a[i - from].audio, b[i - from].audio);
		printf("track %d, direct A against B\n", (int)disc.info.tracks[i].number);
		PrintPlaces("differ", differing);
	}
	for (int i = from; i < total; i++) {
		long first, count;
		range(i, first, count);
		std::vector<int16> out;
		sCancel = false;
		sSkipped.clear();
		bigtime_t began = system_time();
		long got = ParanoiaRead(drive, layout, first, count, out, 1200000000LL);
		double seconds = (system_time() - began) / 1e6;
		printf("paranoia track %d: %ld/%ld sectors, %.0fs (%.1fx)%s |",
			(int)disc.info.tracks[i].number, got, count, seconds, got / 75.0 / seconds,
			sCancel ? " TIMED OUT" : "");
		PrintEvents();
		printf("\n");
		std::set<long> skipped;
		for (long sector : sSkipped)
			skipped.insert(sector - first);
		PrintPlaces("skipped", skipped);
		std::set<long> againstA = DifferentSectors(out, a[i - from].audio);
		std::set<long> againstB = DifferentSectors(out, b[i - from].audio);
		PrintPlaces("differ from A", againstA);
		PrintPlaces("differ from B", againstB);
		if ((long)againstA.size() > got / 2 && got > 100) {
			// most of it differs: see whether it is only shifted
			std::vector<int16> part(out.begin() + 50 * kSectorValues,
				out.begin() + 60 * kSectorValues);
			for (long shift = -2352; shift <= 2352; shift++) {
				if (Differences(part, a[i - from].audio, 50 * kSectorValues + shift * 2) == 0) {
					printf("    start matches A when shifted %ld samples\n", shift);
					break;
				}
			}
		}
		fflush(stdout);
	}
	puts("done");
	return 0;
}


int
main(int argc, char** argv)
{
	Disc disc;
	if (FindDisc(disc) != B_OK || disc.info.tracks.size() < 3) {
		puts("insert an audio CD with at least three tracks");
		return 1;
	}
	printf("disc: %s\n", disc.info.title.String());
	if (argc > 1 && strcmp(argv[1], "clean") == 0)
		return RunClean(disc, argc > 2 ? atoi(argv[2]) : 20);
	if (argc > 1 && strcmp(argv[1], "careful") == 0)
		return RunCareful(disc);
	if (argc > 1 && strcmp(argv[1], "damaged") == 0)
		return RunDamaged(disc, argc > 2 ? atoi(argv[2]) : 3);
	if (argc > 1 && strcmp(argv[1], "drive") == 0) {
		RunPosition(disc);
		RunCache(disc);
		RunWatched(disc);
		return 0;
	}
	return RunFaults(disc);
}
