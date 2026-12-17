// Tries the part of Recover that decides what the drives' readings add up to, without a drive.
// Each case builds readings of a track the way drives give them (some wrong in the same way, some
// right, some shifted) and checks what is believed. Build and run with run.sh on Haiku.

#include "../../Recover.cpp"

#include <stdio.h>
#include <stdlib.h>

// the parts of the app that talk to a drive, which these tests never reach
bool ReadFrames(int, int32, int32, uint8*) { return false; }
void WaveHeader(uint8*, uint32) {}
status_t SetReadSpeed(const char*, int32) { return B_OK; }


static int sFailed = 0;


static void
Expect(bool ok, const char* what)
{
	printf("%s  %s\n", ok ? "pass" : "FAIL", what);
	if (!ok)
		sFailed++;
}


static const int32 kSectors = 300;


static std::vector<uint8>
Truth()
{
	std::vector<uint8> audio((size_t)kSectors * kBlock);
	uint32 state = 12345;
	for (uint8& byte : audio) {
		state = state * 1664525u + 1013904223u;
		byte = (uint8)(state >> 24);
	}
	return audio;
}


// a drive that read every sector (once, or `votes` times) as the audio says
static AlignedPool
Drive(const std::vector<uint8>& audio, uint8 votes)
{
	AlignedPool pool;
	pool.blocks = kSectors;
	pool.have.assign(kSectors, 1);
	pool.data = audio;
	pool.votes.assign(kSectors, votes);
	return pool;
}


// the same, with a sector read wrongly
static AlignedPool
Wrong(const std::vector<uint8>& audio, uint8 votes, int32 sector)
{
	AlignedPool pool = Drive(audio, votes);
	for (int32 i = 0; i < 40; i++)
		pool.data[(size_t)sector * kBlock + 100 + i] ^= 0x5A;
	return pool;
}


struct Setup {
	std::set<uint32> targets;
	std::set<uint32> crcTargets;
	Place place;
};


static Setup
Targets(const std::vector<uint8>& audio)
{
	Setup setup;
	const uint64 samples = (uint64)kSectors * kBlockSamples;
	setup.place.first = 1;
	setup.place.last = samples;
	setup.place.samples = samples;
	uint32 v1 = 0, v2 = 0;
	for (int32 b = 0; b < kSectors; b++) {
		const Share share = ShareOf(audio.data() + (size_t)b * kBlock, b, setup.place);
		v1 += share.v1;
		v2 += share.v2;
	}
	setup.targets.insert(v1);
	setup.targets.insert(v2);
	setup.crcTargets.insert(Crc32Of(audio.data(), audio.size()));
	return setup;
}


// what Recover decides from these readings: the audio it keeps, or nothing if it isn't known
static bool
Decide(const AlignedPool& own, const std::vector<AlignedPool>& others, const Setup& setup,
	std::vector<uint8>& chosen)
{
	PoolAnalysis analysis;
	AnalyzePools(own, kSectors, others, setup.place, setup.targets, setup.crcTargets, true,
		analysis);
	if (!analysis.matched)
		return false;
	chosen = analysis.fixed;
	for (const auto& entry : analysis.picked)
		memcpy(chosen.data() + (size_t)entry.first * kBlock, entry.second.data(), kBlock);
	return true;
}


int
main()
{
	const std::vector<uint8> truth = Truth();
	const Setup setup = Targets(truth);
	std::vector<uint8> chosen;

	// 1. this drive read it right, and five drives that went before all misread sector 120 the
	// same way, three times each: the right reading is believed
	{
		std::vector<AlignedPool> others;
		for (int i = 0; i < 5; i++)
			others.push_back(Wrong(truth, 3, 120));
		const bool ok = Decide(Drive(truth, 1), others, setup, chosen);
		Expect(ok && chosen == truth, "a right reading beats five drives that misread the same way");
	}

	// 2. this drive misread it; one of the others read it right
	{
		std::vector<AlignedPool> others;
		others.push_back(Wrong(truth, 3, 120));
		others.push_back(Drive(truth, 1));
		others.push_back(Wrong(truth, 3, 120));
		const bool ok = Decide(Wrong(truth, 3, 120), others, setup, chosen);
		Expect(ok && chosen == truth, "another drive's right reading is found among wrong ones");
	}

	// 3. every drive misread it the same way: nothing is believed
	{
		std::vector<AlignedPool> others;
		for (int i = 0; i < 4; i++)
			others.push_back(Wrong(truth, 3, 120));
		const bool ok = Decide(Wrong(truth, 3, 120), others, setup, chosen);
		Expect(!ok, "when every drive misreads it the same way, nothing is called right");
	}

	// 4. the decision doesn't depend on the order of the drives
	{
		std::vector<AlignedPool> others;
		others.push_back(Drive(truth, 1));
		for (int i = 0; i < 4; i++)
			others.push_back(Wrong(truth, 3, 120));
		const bool ok = Decide(Wrong(truth, 3, 120), others, setup, chosen);
		Expect(ok && chosen == truth, "the right drive is found wherever it comes in the list");
	}

	// 5. no drive reads it right alone, but this drive saw the right sector twice among four wrong
	// reads: the combination that matches is found
	{
		AlignedPool own = Wrong(truth, 4, 120);
		Candidate wrong, right;
		wrong.data.assign(own.data.begin() + (size_t)120 * kBlock,
			own.data.begin() + (size_t)121 * kBlock);
		wrong.count = 4;
		right.data.assign(truth.begin() + (size_t)120 * kBlock,
			truth.begin() + (size_t)121 * kBlock);
		right.count = 2;
		own.many[120] = { wrong, right };
		const bool ok = Decide(own, std::vector<AlignedPool>(), setup, chosen);
		Expect(ok && chosen == truth, "a right reading seen only twice is found by trying combinations");
	}

	// 6. two sectors in doubt, one in this drive's readings and one in another's: both are tried
	{
		AlignedPool own = Wrong(truth, 3, 50);
		AlignedPool other = Wrong(truth, 3, 200);
		// each drive has the other's sector right, so only the doubtful ones differ
		for (size_t i = 0; i < kBlock; i++) {
			own.data[(size_t)200 * kBlock + i] = truth[(size_t)200 * kBlock + i];
			other.data[(size_t)50 * kBlock + i] = truth[(size_t)50 * kBlock + i];
		}
		Candidate right;
		right.data.assign(truth.begin() + (size_t)50 * kBlock, truth.begin() + (size_t)51 * kBlock);
		right.count = 1;
		Candidate wrong;
		wrong.data.assign(own.data.begin() + (size_t)50 * kBlock,
			own.data.begin() + (size_t)51 * kBlock);
		wrong.count = 3;
		own.many[50] = { wrong, right };
		std::vector<AlignedPool> others(1, other);
		const bool ok = Decide(own, others, setup, chosen);
		Expect(ok && chosen == truth, "doubts in two drives' readings are resolved together");
	}

	printf("%s\n", sFailed == 0 ? "all passed" : "SOME FAILED");
	return sFailed == 0 ? 0 : 1;
}
