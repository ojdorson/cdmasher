#ifndef LOUDNESS_H
#define LOUDNESS_H


#include <String.h>

#include <vector>


// Loudness as ITU-R BS.1770 and EBU R128 measure it: K-weighted energy in 400 ms blocks every
// 100 ms. The blocks are kept so an album's loudness can be gated over all its tracks together.
struct Loudness {
	std::vector<double>	blocks;		// mean square of each block, both channels added
	double				peak = 0;	// the largest sample, as a share of full scale
	bool				valid = false;
};

// Measures a WAV file of 16 bit stereo at 44.1 kHz with the usual 44 byte header.
bool MeasureLoudness(const BString& wav, Loudness& loudness);

// The integrated loudness in LUFS of the blocks of one or more tracks, with the absolute and
// relative gates of R128; -1000 if no block is loud enough to count.
double IntegratedLoudness(const std::vector<const Loudness*>& tracks);

// ReplayGain 2.0 aims at -18 LUFS
double ReplayGainFor(double lufs);


#endif
