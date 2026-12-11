#ifndef CTDB_REPAIR_H
#define CTDB_REPAIR_H


#include <SupportDefs.h>

#include <vector>


// Repairing a damaged rip with the CUETools Database's recovery data (see
// tools/ctdbrepair for the standalone tool this comes from).
//
// Reed-Solomon over GF(2^16). Every 16-bit value of the disc's audio is a symbol; symbol j
// belongs to part j % stride, and the strides 1..N of each part (the first and the tail
// aren't covered) form one codeword. The database holds npar syndromes per part:
// Horner's sum of the part's symbols at alpha^i, stored i-major: data[part + i * stride].
// Differences between those and ours describe the damage; up to npar / 2 wrong symbols in
// each part can be found and corrected.
class RepairEngine {
public:
	// totalSamples: stereo samples from the first audio track to the lead-out.
	// stride is in 16-bit values (twice the database's number).
								RepairEngine(int64 totalSamples, int32 stride, int32 npar);

			bool				Valid() const { return fStrides >= 1; }

	// Adds audio that starts startSample samples into the disc. Call for every
	// track, in any order.
			void				AddSamples(int64 startSample, const int16* samples,
									int64 sampleCount);

			struct Fix {
				int64	index;		// in 16-bit values from the first audio sample
				uint16	xorWith;
			};

	// Compares with the database's syndromes. Returns 0 if they agree, 1 if the
	// differences can be corrected (the fixes are filled in), -1 if they can't.
			int					Decode(const std::vector<uint16>& syndromes,
									std::vector<Fix>& fixes, int32& badParts) const;

private:
			int64				fStride;
			int32				fNpar;
			int64				fStrides;	// codeword length
			std::vector<uint16>	fSyndromes;	// [part * npar + i]
};


#endif
