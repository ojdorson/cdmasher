#include "Recover.h"

#include <File.h>

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <map>
#include <vector>

#include "DriveCalibration.h"
#include "Reader.h"


static const int32 kBlock = kCDFrameSize;			// one sector of the track
static const int32 kBlockSamples = kBlock / 4;
static const int32 kFullPasses = kRecoverFullPasses;
static const int32 kMostRounds = kRecoverMostRounds;
static const int32 kRereadsPerRound = 6;
static const int32 kRunLength = 12;					// frames read together
static const int32 kMostDisputed = 1500;
static const int32 kSlowSpeed = 4;
static const int64 kMostCombinations = 1 << 22;		// 32-bit checksums: keeps chance matches rare
static const bigtime_t kMostTime = 10 * 60 * 1000000LL;
static const int32 kGiveUpAfter = 60;				// frames in a row nothing answers for
static const size_t kMostCandidates = 4;


namespace {

// zlib's way of joining CRC-32s: a CRC is multiplied by x^(8 * the length after it)
uint32
MultiplyMod(uint32 a, uint32 b)
{
	uint32 m = 1u << 31;
	uint32 p = 0;
	for (;;) {
		if (a & m) {
			p ^= b;
			if ((a & (m - 1)) == 0)
				break;
		}
		m >>= 1;
		b = (b & 1) ? (b >> 1) ^ 0xedb88320u : b >> 1;
	}
	return p;
}


uint32
ShiftFor(uint64 bytes)
{
	uint32 table[32];
	uint32 p = 1u << 30;
	table[0] = p;
	for (int n = 1; n < 32; n++) {
		p = MultiplyMod(p, p);
		table[n] = p;
	}
	uint32 result = 1u << 31;
	int k = 3;
	for (uint64 n = bytes; n != 0; n >>= 1, k++) {
		if (n & 1)
			result = MultiplyMod(table[k & 31], result);
	}
	return result;
}


uint32
Crc32Of(const uint8* data, size_t size)
{
	static uint32 table[256];
	static bool ready = false;
	if (!ready) {
		for (uint32 i = 0; i < 256; i++) {
			uint32 c = i;
			for (int k = 0; k < 8; k++)
				c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
		ready = true;
	}
	uint32 crc = 0xffffffffu;
	for (size_t i = 0; i < size; i++)
		crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
	return crc ^ 0xffffffffu;
}


// frames as the drive returned them: one drive reads every frame at the same place, so they
// can be compared whatever its offset
struct Pool {
	int32					frames = 0;
	std::vector<uint8>		first;		// the first valid reading of each frame
	std::vector<char>		have;
	std::vector<int32>		firstCount;
	std::map<int32, std::vector<Candidate> > many;		// frames read more than one way
};


// The track's own place: skipSamples is how far into the first frame read it begins
struct Place {
	int64	skipSamples = 0;
	uint64	first = 1;		// the outer samples AccurateRip leaves out aren't counted
	uint64	last = 0;
	uint64	samples = 0;	// of the track
};


struct Share {
	uint32 v1 = 0;
	uint32 v2 = 0;
};


// What a sector adds to the version 1 and 2 checksums.
Share
ShareOf(const uint8* data, int32 block, const Place& place)
{
	Share share;
	const uint32* samples = reinterpret_cast<const uint32*>(data);
	for (int32 i = 0; i < kBlockSamples; i++) {
		const int64 index = (int64)block * kBlockSamples + i - place.skipSamples;
		if (index < 0 || (uint64)index >= place.samples)
			continue;
		const uint64 position = index + 1;
		if (position < place.first || position > place.last)
			continue;
		const uint64 product = (uint64)samples[i] * position;
		share.v1 += (uint32)product;
		share.v2 += (uint32)(product & 0xffffffff) + (uint32)(product >> 32);
	}
	return share;
}


struct Reading {
	std::vector<uint8>	raw;		// frames as the drive gave them
	std::vector<char>	ok;
};


struct SpanOptions {
	int									attempts = 1;	// reads of a frame that fails
	const std::vector<char>*			skip = NULL;	// frames not to read (by place in "marks")
	std::vector<char>*					failed = NULL;	// where to note the frames that failed
	int32								base = 0;		// the first frame's place in those
	const std::function<void(int32)>*	tick = NULL;	// told how many frames are done
	bigtime_t*							errorTime = NULL;	// total spent on reads that failed
	std::vector<char>*					slow = NULL;	// frames not worth another try: slow to fail
};

static const bigtime_t kSlowFailure = 3000000;		// a drive that takes this long to give up
static const bigtime_t kErrorBudget = 45000000;		// then the next stretch is skipped unread


// Reads frames [from, from + count): zeros outside the audio, a flag for each that failed.
// False if the drive stopped answering.
bool
ReadSpan(int device, int32 from, int32 count, int32 firstFrame, int32 endFrame, Reading& reading,
	const std::atomic<bool>& cancel, const SpanOptions& options = SpanOptions())
{
	reading.raw.assign((size_t)count * kCDFrameSize, 0);
	reading.ok.assign(count, 0);
	int32 failedInARow = 0;
	auto tell = [&](int32 done) {
		if (options.tick != NULL)
			(*options.tick)(done);
	};
	auto skipped = [&](int32 i) {
		return options.skip != NULL && (*options.skip)[options.base + i];
	};
	for (int32 i = 0; i < count && !cancel;) {
		const int32 frame = from + i;
		if (frame < firstFrame || frame >= endFrame) {
			reading.ok[i++] = 1;
			continue;
		}
		if (skipped(i)) {
			i++;
			continue;
		}
		int32 run = std::min<int32>(27, count - i);
		run = std::min(run, endFrame - frame);
		// a request stops at the first frame that can't be read, so it is cut short there
		for (int32 k = 1; k < run; k++) {
			if (skipped(i + k)) {
				run = k;
				break;
			}
		}
		bigtime_t began = system_time();
		if (ReadFrames(device, frame, run, reading.raw.data() + (size_t)i * kCDFrameSize)) {
			std::fill(reading.ok.begin() + i, reading.ok.begin() + i + run, 1);
			i += run;
			failedInARow = 0;
			tell(i);
			continue;
		}
		if (options.errorTime != NULL)
			*options.errorTime += system_time() - began;
		int32 skipLength = 1;
		for (int32 k = 0; k < run && !cancel; k++) {
			bool read = false;
			bigtime_t tookLast = 0;
			for (int attempt = 0; attempt < options.attempts && !read; attempt++) {
				began = system_time();
				read = ReadFrames(device, frame + k, 1,
					reading.raw.data() + (size_t)(i + k) * kCDFrameSize);
				tookLast = system_time() - began;
				if (!read && options.errorTime != NULL)
					*options.errorTime += tookLast;
				if (!read && tookLast > kSlowFailure)
					break;
			}
			reading.ok[i + k] = read;
			if (!read && options.failed != NULL)
				(*options.failed)[options.base + i + k] = 1;
			if (!read && options.slow != NULL && tookLast > kSlowFailure)
				(*options.slow)[options.base + i + k] = 1;
			if (read)
				skipLength = 1;
			else if (options.errorTime != NULL && *options.errorTime > kErrorBudget
					&& failedInARow >= 1) {
				// the budget is spent: the next stretch counts as lost, unread
				for (int32 s = 0; s < skipLength && k + 1 < run; s++) {
					k++;
					if (options.failed != NULL)
						(*options.failed)[options.base + i + k] = 1;
					if (options.slow != NULL)
						(*options.slow)[options.base + i + k] = 1;
					tell(i + k + 1);
				}
				skipLength = std::min<int32>(skipLength * 2, 32);
			}
			failedInARow = read ? 0 : failedInARow + 1;
			if (failedInARow >= kGiveUpAfter) {
				// a scratch fails frame after frame; a drive that has gone fails them all
				std::vector<uint8> probe(kCDFrameSize);
				if (!ReadFrames(device, firstFrame, 1, probe.data())
						&& !ReadFrames(device, firstFrame, 1, probe.data()))
					return false;
				failedInARow = 0;
			}
			tell(i + k + 1);
		}
		i += run;
	}
	return true;
}


void
SortByCount(std::vector<Candidate>& list)
{
	std::stable_sort(list.begin(), list.end(),
		[](const Candidate& a, const Candidate& b) { return a.count > b.count; });
}


// Adds a reading to a list, counting it with an identical one.
void
AddTo(std::vector<Candidate>& list, const uint8* data, int32 count)
{
	for (Candidate& candidate : list) {
		if (memcmp(candidate.data.data(), data, kBlock) == 0) {
			candidate.count += count;
			return;
		}
	}
	Candidate fresh;
	fresh.data.assign(data, data + kBlock);
	fresh.count = count;
	list.push_back(fresh);
}


// Adds what a reading gave for a frame to the pool.
void
Add(Pool& pool, int32 frame, const uint8* data)
{
	if (!pool.have[frame]) {
		memcpy(pool.first.data() + (size_t)frame * kBlock, data, kBlock);
		pool.have[frame] = 1;
		pool.firstCount[frame] = 1;
		return;
	}
	auto found = pool.many.find(frame);
	if (found == pool.many.end()) {
		if (memcmp(pool.first.data() + (size_t)frame * kBlock, data, kBlock) == 0) {
			pool.firstCount[frame]++;
			return;
		}
		Candidate old;
		old.data.assign(pool.first.begin() + (size_t)frame * kBlock,
			pool.first.begin() + (size_t)(frame + 1) * kBlock);
		old.count = pool.firstCount[frame];
		found = pool.many.emplace(frame, std::vector<Candidate>{ old }).first;
	}
	AddTo(found->second, data, 1);
}


void
AddReading(Pool& pool, const Reading& reading)
{
	for (int32 f = 0; f < pool.frames; f++) {
		if (reading.ok[f])
			Add(pool, f, reading.raw.data() + (size_t)f * kCDFrameSize);
	}
}


// The readings of one frame, most seen first.
void
FrameReadings(Pool& pool, int32 frame, std::vector<Candidate>& out)
{
	out.clear();
	if (!pool.have[frame])
		return;
	auto found = pool.many.find(frame);
	if (found != pool.many.end()) {
		SortByCount(found->second);
		out = found->second;
		return;
	}
	Candidate only;
	only.data.assign(pool.first.begin() + (size_t)frame * kBlock,
		pool.first.begin() + (size_t)(frame + 1) * kBlock);
	only.count = pool.firstCount[frame];
	out.push_back(only);
}


// The pool as the track has it. A sector with the offset's remainder spans two frames, and
// both must be right, so its readings are the pairs seen, counted by the weaker half.
void
BuildAligned(Pool& pool, int32 skip, int32 blocks, AlignedPool& out)
{
	out = AlignedPool();
	out.blocks = blocks;
	out.have.assign(blocks, 0);
	out.data.assign((size_t)blocks * kBlock, 0);
	out.votes.assign(blocks, 0);
	std::vector<Candidate> first, second;
	for (int32 b = 0; b < blocks; b++) {
		FrameReadings(pool, b, first);
		std::vector<Candidate> list;
		if (skip == 0) {
			list = first;
		} else {
			FrameReadings(pool, b + 1, second);
			for (size_t i = 0; i < first.size() && i < 3; i++) {
				for (size_t k = 0; k < second.size() && k < 3; k++) {
					uint8 joined[kCDFrameSize];
					memcpy(joined, first[i].data.data() + skip, kBlock - skip);
					memcpy(joined + (kBlock - skip), second[k].data.data(), skip);
					const int32 count = std::min(first[i].count, second[k].count);
					AddTo(list, joined, count);
				}
			}
			// the same pair can come up twice: keep the better count, not the sum
		}
		if (list.empty())
			continue;
		SortByCount(list);
		if (list.size() > kMostCandidates)
			list.resize(kMostCandidates);
		out.have[b] = 1;
		memcpy(out.data.data() + (size_t)b * kBlock, list[0].data.data(), kBlock);
		out.votes[b] = std::min(255, list[0].count);
		if (list.size() > 1)
			out.many[b] = list;
	}
}


// the readings of one sector across every drive, most seen first
void
Gather(const std::vector<const AlignedPool*>& pools, int32 block, std::vector<Candidate>& out)
{
	out.clear();
	for (const AlignedPool* pool : pools) {
		if (!pool->have[block])
			continue;
		auto found = pool->many.find(block);
		if (found != pool->many.end()) {
			for (const Candidate& candidate : found->second)
				AddTo(out, candidate.data.data(), candidate.count);
		} else
			AddTo(out, pool->data.data() + (size_t)block * kBlock, pool->votes[block]);
	}
	SortByCount(out);
}


// one reading clearly outnumbering the others
bool
Settled(const std::vector<Candidate>& list)
{
	if (list.empty())
		return false;
	if (list.size() == 1)
		return true;
	return list[0].count >= 3 && list[0].count >= 2 * list[1].count;
}


// Whether the readings so far already agree on every sector and add up to what a database
// has for the track.
bool
AlignedMatches(const AlignedPool& aligned, int32 frameCount, const Place& place,
	const std::set<uint32>& targets, const std::set<uint32>& crcTargets)
{
	const std::vector<const AlignedPool*> pools(1, &aligned);
	std::vector<uint8> audio((size_t)frameCount * kBlock, 0);
	std::vector<Candidate> list;
	uint32 v1 = 0, v2 = 0;
	for (int32 b = 0; b < frameCount; b++) {
		Gather(pools, b, list);
		if (list.size() != 1)
			return false;
		memcpy(audio.data() + (size_t)b * kBlock, list[0].data.data(), kBlock);
		const Share share = ShareOf(list[0].data.data(), b, place);
		v1 += share.v1;
		v2 += share.v2;
	}
	return targets.count(v1) != 0 || targets.count(v2) != 0
		|| (!crcTargets.empty() && crcTargets.count(Crc32Of(audio.data(), audio.size())) != 0);
}


bool
MatchesSoFar(Pool& pool, int64 skip, int32 frameCount, const Place& place,
	const std::set<uint32>& targets, const std::set<uint32>& crcTargets)
{
	AlignedPool aligned;
	BuildAligned(pool, (int32)skip, frameCount, aligned);
	return AlignedMatches(aligned, frameCount, place, targets, crcTargets);
}


// Tries combinations of the candidates for the sectors in doubt.
struct Search {
	const std::vector<std::vector<Share> >* shares;
	const std::set<uint32>* targets;
	const std::set<uint32>* crcTargets = NULL;			// the whole track's CRC-32, from CTDB
	const std::vector<std::vector<uint32> >* crcDelta = NULL;
	std::vector<int32> choice;
	std::vector<int32> found;
	int32 matches = 0;
	int64 tried = 0;
	int32 foundScore = -1;
	const std::vector<std::vector<int32> >* counts;

	void Go(size_t at, uint32 v1, uint32 v2, int32 score, uint32 crc)
	{
		if (at == shares->size()) {
			tried++;
			if (targets->count(v1) != 0 || targets->count(v2) != 0
					|| (crcTargets != NULL && crcTargets->count(crc) != 0)) {
				matches++;
				// several matches mean the differences lie where the database doesn't look;
				// the one the readings agreed on most is the likelier
				if (score > foundScore) {
					foundScore = score;
					found = choice;
				}
			}
			return;
		}
		for (size_t c = 0; c < (*shares)[at].size() && matches < 4; c++) {
			choice[at] = c;
			Go(at + 1, v1 + (*shares)[at][c].v1, v2 + (*shares)[at][c].v2,
				score + (*counts)[at][c], crc ^ (crcDelta != NULL ? (*crcDelta)[at][c] : 0));
		}
	}
};

// What the readings of every drive so far add up to for a track: whether some drive's readings
// alone agree with a database, whether a combination of the readings in doubt does, and which
// sectors are still undecided. Nothing here reads a drive, so it can be tried without one.
struct PoolAnalysis {
	bool								matched = false;
	std::map<int32, std::vector<uint8> >	picked;		// what the matching combination has
	std::map<int32, std::vector<Candidate> >	multi;	// sectors read differently by someone
	std::set<int32>						unread;
	std::set<int32>						undecided;
	std::vector<uint8>					fixed;		// the reading of every other sector
	std::vector<uint8>					bestVotes;	// the reads behind each sector's best reading
	int32								misaligned = 0;
	int32								drives = 1;
	int32								disputed = 0;
	int32								unreadCount = 0;
	int64								combinations = 0;
	int32								matches = 0;
	int32								soleSource = 0;	// 1: this drive's readings matched alone, 2: another drive's
};


void
AnalyzePools(const AlignedPool& own, int32 frameCount, const std::vector<AlignedPool>& others,
	const Place& place, const std::set<uint32>& targets, const std::set<uint32>& crcTargets,
	bool canSearch, PoolAnalysis& a)
{
	std::vector<const AlignedPool*> pools;
	std::vector<Candidate> list;
	auto& multi = a.multi;
	auto& unread = a.unread;
	auto& undecided = a.undecided;
	auto& fixed = a.fixed;
	auto& bestVotes = a.bestVotes;
	auto& picked = a.picked;
	if (bestVotes.empty())
		bestVotes.assign(frameCount, 0);
	a.matched = false;
	pools.assign(1, &own);
	a.misaligned = 0;
	// a drive whose readings alone agree with a database is believed: the votes of other
	// drives, which may all misread a spot in the same way, can't outweigh it
	const AlignedPool* sole = NULL;
	if (canSearch) {
		if (AlignedMatches(own, frameCount, place, targets, crcTargets))
			sole = &own;
		for (size_t k = 0; sole == NULL && k < others.size(); k++) {
			if (AlignedMatches(others[k], frameCount, place, targets, crcTargets))
				sole = &others[k];
		}
	}
	for (const AlignedPool& other : others) {
		if (sole != NULL)
			break;
		// drives with the right offsets agree on nearly every sector; one that doesn't is
		// shifted, and its readings would only muddy the vote
		int64 shared = 0, same = 0;
		for (int32 b = 0; b < frameCount; b++) {
			if (!own.have[b] || !other.have[b] || own.many.count(b) != 0
					|| other.many.count(b) != 0)
				continue;
			shared++;
			if (memcmp(own.data.data() + (size_t)b * kBlock,
					other.data.data() + (size_t)b * kBlock, kBlock) == 0)
				same++;
		}
		if (shared >= 100 && same * 2 < shared)
			a.misaligned++;
		else
			pools.push_back(&other);
	}
	a.soleSource = sole == NULL ? 0 : sole == &own ? 1 : 2;
	if (sole != NULL) {
		pools.assign(1, sole);
		a.misaligned = 0;
	}
	a.drives = pools.size();

	multi.clear();
	unread.clear();
	undecided.clear();
	fixed.assign((size_t)frameCount * kBlock, 0);
	for (int32 b = 0; b < frameCount; b++) {
		Gather(pools, b, list);
		if (list.empty()) {
			unread.insert(b);
			continue;
		}
		memcpy(fixed.data() + (size_t)b * kBlock, list[0].data.data(), kBlock);
		bestVotes[b] = (uint8)std::min<int32>(255, list[0].count);
		if (list.size() > 1) {
			if (list.size() > kMostCandidates)
				list.resize(kMostCandidates);
			multi[b] = list;
			if (!Settled(list))
				undecided.insert(b);
		}
	}
	a.disputed = undecided.size();
	a.unreadCount = unread.size();
	if (multi.empty() && unread.empty() && !canSearch)
		return;

	// first the sectors the readings disagree about; if no combination matches, and some sector
	// has a minority reading behind a settled majority, those are tried too: the majority may be
	// what several drives misread in the same way
	for (int phase = 0; phase < 2 && canSearch && undecided.size() < 400; phase++) {
		const bool widenSettled = phase == 1;
		if (widenSettled && multi.size() == undecided.size())
			break;
		// every combination of what was seen for the sectors not yet settled
		std::vector<int32> order;
		for (const auto& entry : multi)
			order.push_back(entry.first);
		std::stable_sort(order.begin(), order.end(), [&](int32 a, int32 b) {
			return multi[a][0].count - multi[a][1].count
				< multi[b][0].count - multi[b][1].count;
		});
		std::vector<int32> width(order.size(), 1);
		int64 total = 1;
		for (int32 want : { 2, 3 }) {
			for (size_t k = 0; k < order.size(); k++) {
				if (!widenSettled && undecided.count(order[k]) == 0)
					continue;
				const int32 have = std::min<int32>(want, multi[order[k]].size());
				if (have <= width[k] || total / width[k] * have > kMostCombinations)
					continue;
				total = total / width[k] * have;
				width[k] = have;
			}
		}
		// the rest of the track, with the sectors that vary taken out
		uint32 base1 = 0, base2 = 0;
		for (int32 b = 0; b < frameCount; b++) {
			if (multi.count(b) != 0 || unread.count(b) != 0)
				continue;
			const Share share = ShareOf(fixed.data() + (size_t)b * kBlock, b, place);
			base1 += share.v1;
			base2 += share.v2;
		}
		std::vector<std::vector<Share> > shares;
		std::vector<std::vector<int32> > counts;
		std::vector<int32> where;
		for (size_t k = 0; k < order.size(); k++) {
			const std::vector<Candidate>& choices = multi[order[k]];
			if (width[k] == 1) {
				const Share share = ShareOf(choices[0].data.data(), order[k], place);
				base1 += share.v1;
				base2 += share.v2;
				continue;
			}
			std::vector<Share> mine;
			std::vector<int32> count;
			for (int32 c = 0; c < width[k]; c++) {
				mine.push_back(ShareOf(choices[c].data.data(), order[k], place));
				count.push_back(choices[c].count);
			}
			shares.push_back(mine);
			counts.push_back(count);
			where.push_back(order[k]);
		}
		// CTDB knows the whole track's CRC-32. Changing one sector changes it by that
		// sector's difference moved along by the audio after it, so each choice adds one
		// number
		std::vector<std::vector<uint32> > crcDelta;
		uint32 crcBase = 0;
		const bool useCRC = !crcTargets.empty() && unread.empty();
		if (useCRC) {
			crcBase = Crc32Of(fixed.data(), (size_t)frameCount * kBlock);
			for (size_t k = 0; k < where.size(); k++) {
				const std::vector<Candidate>& choices = multi[where[k]];
				const uint32 first = Crc32Of(choices[0].data.data(), kBlock);
				const uint32 shift = ShiftFor((uint64)(frameCount - 1 - where[k]) * kBlock);
				std::vector<uint32> deltas;
				for (size_t c = 0; c < shares[k].size(); c++) {
					deltas.push_back(MultiplyMod(shift,
						Crc32Of(choices[c].data.data(), kBlock) ^ first));
				}
				crcDelta.push_back(deltas);
			}
		}
		Search search;
		search.shares = &shares;
		search.counts = &counts;
		search.targets = &targets;
		if (useCRC) {
			search.crcTargets = &crcTargets;
			search.crcDelta = &crcDelta;
		}
		search.choice.assign(shares.size(), 0);
		search.Go(0, base1, base2, 0, crcBase);
		a.combinations = search.tried;
		a.matches = search.matches;
		if (search.matches > 0) {
			a.matched = true;
			for (size_t k = 0; k < order.size(); k++) {
				size_t pick = 0;
				for (size_t w = 0; w < where.size(); w++) {
					if (where[w] == order[k])
						pick = search.found[w];
				}
				picked[order[k]] = multi[order[k]][pick].data;
			}
			return;
		}
	}
}


}	// namespace


static const char kPoolMagic[8] = { 'C', 'D', 'M', 'P', 'O', 'O', 'L', '1' };


bool
SaveAlignedPool(const AlignedPool& pool, const BString& path)
{
	if (!pool.Valid())
		return false;
	BFile file(path.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK)
		return false;
	auto put = [&](const void* data, size_t size) {
		return file.Write(data, size) == (ssize_t)size;
	};
	uint32 head[2] = { (uint32)pool.blocks, (uint32)pool.many.size() };
	bool ok = put(kPoolMagic, 8) && put(head, sizeof(head)) && put(pool.have.data(), pool.blocks)
		&& put(pool.data.data(), pool.data.size()) && put(pool.votes.data(), pool.blocks);
	for (const auto& entry : pool.many) {
		uint32 one[2] = { (uint32)entry.first, (uint32)entry.second.size() };
		ok = ok && put(one, sizeof(one));
		for (const Candidate& candidate : entry.second) {
			uint32 count = candidate.count;
			ok = ok && put(&count, sizeof(count)) && put(candidate.data.data(), kBlock);
		}
	}
	return ok;
}


bool
LoadAlignedPool(const BString& path, int32 blocks, AlignedPool& pool)
{
	BFile file(path.String(), B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return false;
	auto get = [&](void* data, size_t size) {
		return file.Read(data, size) == (ssize_t)size;
	};
	char magic[8];
	uint32 head[2];
	if (!get(magic, 8) || memcmp(magic, kPoolMagic, 8) != 0 || !get(head, sizeof(head))
			|| (int32)head[0] != blocks)
		return false;
	pool = AlignedPool();
	pool.blocks = blocks;
	pool.have.resize(blocks);
	pool.data.resize((size_t)blocks * kBlock);
	pool.votes.resize(blocks);
	if (!get(pool.have.data(), blocks) || !get(pool.data.data(), pool.data.size())
			|| !get(pool.votes.data(), blocks))
		return false;
	for (uint32 i = 0; i < head[1]; i++) {
		uint32 one[2];
		if (!get(one, sizeof(one)) || (int32)one[0] >= blocks || one[1] > 64)
			return false;
		std::vector<Candidate> list(one[1]);
		for (Candidate& candidate : list) {
			uint32 count;
			candidate.data.resize(kBlock);
			if (!get(&count, sizeof(count)) || !get(candidate.data.data(), kBlock))
				return false;
			candidate.count = count;
		}
		pool.many[one[0]] = list;
	}
	return true;
}


status_t
RecoverTrack(const BString& devicePath, int32 startFrame, int32 frameCount, int32 offset,
	int32 firstFrame, int32 endFrame, bool firstTrack, bool lastTrack,
	const std::set<uint32>& targets, const std::set<uint32>& crcTargets,
	const std::vector<AlignedPool>& others,
	int32 normalSpeed, const BString& targetPath, const std::atomic<bool>& cancel,
	const std::function<void(float, int, int, int)>& progress,
	const std::function<void(const void*, size_t)>& receive, RecoverResult& result)
{
	if (devicePath.IsEmpty() || startFrame <= 0 || frameCount <= 0 || endFrame <= firstFrame)
		return B_BAD_VALUE;
	const bigtime_t began = system_time();

	// the corrected track starts "skip" bytes into the frame at "from"
	const int64 shift = (int64)offset * 4;
	int64 whole = shift / kCDFrameSize;
	int64 skip = shift % kCDFrameSize;
	if (skip < 0) {
		skip += kCDFrameSize;
		whole--;
	}
	const int32 from = startFrame + whole;
	const int32 needed = frameCount + (skip > 0 ? 1 : 0);

	const uint64 samples = (uint64)frameCount * kBlockSamples;
	Place place;		// in the track's own sectors
	place.first = firstTrack ? 5 * kBlockSamples : 1;
	place.last = lastTrack && samples > 5 * kBlockSamples ? samples - 5 * kBlockSamples : samples;
	place.samples = samples;

	Pool pool;
	pool.frames = needed;
	pool.first.assign((size_t)needed * kBlock, 0);
	pool.have.assign(needed, 0);
	pool.firstCount.assign(needed, 0);

	int device = open(devicePath.String(), O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return errno;
	struct SpeedBack {
		BString path;
		int32 speed;
		bool set = false;
		~SpeedBack()
		{
			if (set)
				SetReadSpeed(path.String(), speed);
		}
	} speedBack;
	speedBack.path = devicePath;
	speedBack.speed = normalSpeed;

	Reading reading;
	status_t status = B_OK;
	// frames the drive reported an error for in the first pass aren't read again in the next two:
	// each costs seconds, and the rounds that follow come back to them
	std::vector<char> failedOnce(needed, 0);
	std::vector<int> failCount(needed, 0);
	std::vector<char> slowToFail(needed, 0);	// frames the drive took seconds to refuse
	bigtime_t passErrorTime = 0;
	for (int32 pass = 0; pass < kFullPasses && !cancel; pass++) {
		const std::function<void(int32)> tick = [&, pass](int32 done) {
			progress((float)done / needed, 0, pass + 1, 0);
		};
		SpanOptions options;
		options.attempts = 1;
		options.skip = pass == 0 ? NULL : &failedOnce;
		options.failed = pass == 0 ? &failedOnce : NULL;
		options.errorTime = pass == 0 ? &passErrorTime : NULL;
		options.slow = pass == 0 ? &slowToFail : NULL;
		options.tick = &tick;
		progress(0, 0, pass + 1, 0);
		if (!ReadSpan(device, from, needed, firstFrame, endFrame, reading, cancel, options)) {
			result.noAnswer = true;
			if (pass == 0)
				status = B_IO_ERROR;
			break;
		}
		AddReading(pool, reading);
		result.passes++;
		// a track the drive read cleanly the first time needs no more passes
		if (pass + 1 < kFullPasses && (!targets.empty() || !crcTargets.empty())
				&& MatchesSoFar(pool, skip, frameCount, place, targets, crcTargets))
			break;
	}

	for (int32 f = 0; f < needed; f++) {
		if (failedOnce[f] && !pool.have[f])
			failCount[f] = slowToFail[f] ? 3 : 1;	// not worth asking this drive again
		result.failedFrames += failedOnce[f] ? 1 : 0;
	}
	result.errorSeconds = passErrorTime / 1e6;

	AlignedPool own;
	result.drives = 1 + others.size();
	bool matched = false;
	const bool canSearch = !targets.empty() || !crcTargets.empty();
	PoolAnalysis analysis;
	auto& picked = analysis.picked;
	auto& multi = analysis.multi;
	auto& unread = analysis.unread;
	auto& undecided = analysis.undecided;
	auto& fixed = analysis.fixed;
	auto& bestVotes = analysis.bestVotes;
	bestVotes.assign(frameCount, 0);

	for (int32 round = 0; status == B_OK && !cancel; round++) {
		BuildAligned(pool, (int32)skip, frameCount, own);
		AnalyzePools(own, frameCount, others, place, targets, crcTargets, canSearch, analysis);
		result.misaligned = analysis.misaligned;
		result.drives = analysis.drives;
		result.disputed = analysis.disputed;
		result.unread = analysis.unreadCount;
		result.combinations = analysis.combinations;
		result.matches = analysis.matches;
		result.decidedBy = analysis.soleSource;
		if (analysis.matched) {
			matched = true;
			break;
		}
		if (undecided.empty() && unread.empty())
			break;
		if (round >= kMostRounds || (int32)(undecided.size() + unread.size()) > kMostDisputed
				|| system_time() - began > kMostTime)
			break;

		// the frames of those sectors, read again in runs, after looking elsewhere; each round
		// at another speed and from the other end, since a drive errs differently each way
		static const int32 kSpeeds[] = { kSlowSpeed, 2, 8, kSlowSpeed };
		SetReadSpeed(devicePath.String(), kSpeeds[round % 4]);
		speedBack.set = true;
		// a frame the drive has refused three times in a row isn't asked again: it can't be read
		std::set<int32> frames;
		auto want = [&](int32 f) {
			if (f < needed && !(failCount[f] >= 3 && !pool.have[f]))
				frames.insert(f);
		};
		for (int32 b : undecided) {
			want(b);
			if (skip > 0)
				want(b + 1);
		}
		for (int32 b : unread) {
			want(b);
			if (skip > 0)
				want(b + 1);
		}
		if (frames.empty())
			break;
		std::vector<std::pair<int32, int32> > runs;		// first frame, length
		for (int32 f : frames) {
			if (!runs.empty() && f - (runs.back().first + runs.back().second) <= 1
					&& runs.back().second < kRunLength)
				runs.back().second = f - runs.back().first + 1;
			else
				runs.push_back({ f, 1 });
		}
		if (round % 2 == 1)
			std::reverse(runs.begin(), runs.end());
		int32 done = 0;
		for (const auto& run : runs) {
			progress((float)done / frames.size(), 1,
				(int)(undecided.size() + unread.size()), round + 1);
			for (int32 r = 0; r < kRereadsPerRound && !cancel; r++) {
				// somewhere far off, so the drive reads this place afresh
				Reading away;
				const int32 far = run.first < needed / 2 ? run.first + 4000 : run.first - 4000;
				ReadSpan(device, std::max(firstFrame, from + far), 1, firstFrame, endFrame, away,
					cancel);
				ReadSpan(device, from + run.first, run.second, firstFrame, endFrame, reading,
					cancel);
				for (int32 k = 0; k < run.second; k++) {
					if (reading.ok[k]) {
						Add(pool, run.first + k, reading.raw.data() + (size_t)k * kCDFrameSize);
						failCount[run.first + k] = 0;
					} else
						failCount[run.first + k]++;
				}
				result.rereads++;
				if (system_time() - began > kMostTime)
					break;
			}
			done += run.second;
			if (system_time() - began > kMostTime)
				break;
		}
	}
	close(device);
	if (status != B_OK)
		return status;
	if (cancel)
		return B_CANCELED;

	result.matched = matched;
	own = AlignedPool();
	if (!matched) {
		for (int32 b : unread)
			result.doubtFrames.push_back(b);
		for (int32 b : undecided)
			result.doubtFrames.push_back(b);
		std::sort(result.doubtFrames.begin(), result.doubtFrames.end());
	}

	// the file: what matched, else the reading seen most often
	BFile file(targetPath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK)
		return file.InitCheck();
	const int64 size = (int64)frameCount * kBlock;
	uint8 header[44];
	WaveHeader(header, size);
	if (file.Write(header, sizeof(header)) != (ssize_t)sizeof(header))
		return B_DEVICE_FULL;
	std::vector<uint8> out = fixed;
	out.resize((size_t)size, 0);
	for (const auto& entry : picked)
		memcpy(out.data() + (size_t)entry.first * kBlock, entry.second.data(), kBlock);
	if (file.Write(out.data(), out.size()) != (ssize_t)out.size())
		return B_DEVICE_FULL;
	receive(out.data(), out.size());

	// what is known of the track now: a signature for each sector, the audio only where in doubt
	SectorSigs& state = result.state;
	state.sectors = frameCount;
	state.votes = bestVotes;
	state.crc.assign(frameCount, 0);
	state.v1.assign(frameCount, 0);
	state.v2.assign(frameCount, 0);
	for (int32 b = 0; b < frameCount; b++) {
		const uint8* sector = out.data() + (size_t)b * kBlock;
		state.crc[b] = Crc32Of(sector, kBlock);
		const Share share = ShareOf(sector, b, place);
		state.v1[b] = share.v1;
		state.v2[b] = share.v2;
	}
	if (!matched) {
		for (int32 b : undecided) {
			auto found = multi.find(b);
			if (found != multi.end())
				state.doubt[b] = found->second;
		}
	}
	return B_OK;
}
