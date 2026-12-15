#include "Loudness.h"

#include <File.h>

#include <math.h>

#include <algorithm>


namespace {

struct Biquad {
	double b0, b1, b2, a1, a2;
	double z1[2] = { 0, 0 };
	double z2[2] = { 0, 0 };

	double Run(int channel, double x)
	{
		const double y = b0 * x + z1[channel];
		z1[channel] = b1 * x - a1 * y + z2[channel];
		z2[channel] = b2 * x - a2 * y;
		return y;
	}
};


// the two filters of K-weighting for any sample rate, as the standard gives them: a high shelf of
// +4 dB at 1.68 kHz, then a high pass at 38 Hz
void
KWeighting(double rate, Biquad& shelf, Biquad& pass)
{
	{
		const double gain = 3.99984385397, f0 = 1681.9744509555319, q = 0.7071752369554193;
		const double A = pow(10.0, gain / 40.0);
		const double w0 = 2 * M_PI * f0 / rate;
		const double alpha = sin(w0) / (2 * q);
		const double c = cos(w0);
		const double a0 = (A + 1) - (A - 1) * c + 2 * sqrt(A) * alpha;
		shelf.b0 = A * ((A + 1) + (A - 1) * c + 2 * sqrt(A) * alpha) / a0;
		shelf.b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0;
		shelf.b2 = A * ((A + 1) + (A - 1) * c - 2 * sqrt(A) * alpha) / a0;
		shelf.a1 = 2 * ((A - 1) - (A + 1) * c) / a0;
		shelf.a2 = ((A + 1) - (A - 1) * c - 2 * sqrt(A) * alpha) / a0;
	}
	{
		const double f0 = 38.13547087613982, q = 0.5003270373253953;
		const double w0 = 2 * M_PI * f0 / rate;
		const double alpha = sin(w0) / (2 * q);
		const double c = cos(w0);
		const double a0 = 1 + alpha;
		pass.b0 = ((1 + c) / 2) / a0;
		pass.b1 = (-(1 + c)) / a0;
		pass.b2 = ((1 + c) / 2) / a0;
		pass.a1 = (-2 * c) / a0;
		pass.a2 = (1 - alpha) / a0;
	}
}

}	// namespace


bool
MeasureLoudness(const BString& wav, Loudness& loudness)
{
	loudness = Loudness();
	BFile file(wav.String(), B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size <= 44 + 4 * 17640
			|| file.Seek(44, SEEK_SET) != 44)
		return false;
	const double rate = 44100;
	const size_t hop = 4410;		// 100 ms
	Biquad shelf, pass;
	KWeighting(rate, shelf, pass);
	std::vector<double> segments;	// the energy of each 100 ms, both channels added
	double segment = 0;
	size_t inSegment = 0;
	int32 peak = 0;
	std::vector<int16> buffer(2 * 32768);
	for (;;) {
		const ssize_t bytes = file.Read(buffer.data(), buffer.size() * sizeof(int16));
		if (bytes <= 0)
			break;
		const size_t frames = bytes / 4;
		for (size_t i = 0; i < frames; i++) {
			for (int channel = 0; channel < 2; channel++) {
				const int32 sample = buffer[2 * i + channel];
				peak = std::max(peak, sample < 0 ? -sample : sample);
				const double y = pass.Run(channel, shelf.Run(channel, sample / 32768.0));
				segment += y * y;
			}
			if (++inSegment == hop) {
				segments.push_back(segment);
				segment = 0;
				inSegment = 0;
			}
		}
	}
	if (segments.size() < 4)
		return false;
	// 400 ms, a block every 100 ms: four segments at a time
	for (size_t i = 0; i + 4 <= segments.size(); i++) {
		const double energy = segments[i] + segments[i + 1] + segments[i + 2] + segments[i + 3];
		loudness.blocks.push_back(energy / (4.0 * hop));
	}
	loudness.peak = peak / 32768.0;
	loudness.valid = true;
	return true;
}


static double
LoudnessOf(double energy)
{
	return -0.691 + 10 * log10(energy);
}


double
IntegratedLoudness(const std::vector<const Loudness*>& tracks)
{
	// blocks quieter than -70 LUFS never count; then those 10 LU under what's left don't either
	double sum = 0;
	size_t count = 0;
	for (const Loudness* track : tracks) {
		for (double energy : track->blocks) {
			if (energy > 0 && LoudnessOf(energy) > -70) {
				sum += energy;
				count++;
			}
		}
	}
	if (count == 0)
		return -1000;
	const double relative = LoudnessOf(sum / count) - 10;
	sum = 0;
	count = 0;
	for (const Loudness* track : tracks) {
		for (double energy : track->blocks) {
			if (energy > 0 && LoudnessOf(energy) > -70 && LoudnessOf(energy) > relative) {
				sum += energy;
				count++;
			}
		}
	}
	return count == 0 ? -1000 : LoudnessOf(sum / count);
}


double
ReplayGainFor(double lufs)
{
	return -18.0 - lufs;
}
