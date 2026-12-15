#include "RecordCheck.h"

#include <Node.h>
#include <TypeConstants.h>

#include "AccurateRip.h"
#include "CTDB.h"


// zlib's way of joining two CRC-32s: the first is multiplied by x^(8 * length of the second)
static uint32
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


static uint32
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


// the CRC-32 of the whole track, from the CRC-32 of each sector
static uint32
TrackCRC(const SectorSigs& state)
{
	const uint32 shift = ShiftFor(2352);
	uint32 crc = 0;
	for (int32 b = 0; b < state.sectors; b++)
		crc = b == 0 ? state.crc[0] : MultiplyMod(shift, crc) ^ state.crc[b];
	return crc;
}


RecheckOutcome
RecheckRecord(const TrackRecord& record, bool useAccurateRip, bool useCTDB)
{
	RecheckOutcome outcome;
	if (!record.state.Valid() || record.toc.size() < 2)
		return outcome;
	const std::vector<uint32> offsets = FullOffsets(record);
	const int32 tracks = (int32)record.toc.size() - 1;
	const int32 number = record.trackNumber - record.firstTrack;
	if (number < 0 || number >= tracks)
		return outcome;
	uint32 v1 = 0, v2 = 0;
	for (int32 b = 0; b < record.state.sectors; b++) {
		v1 += record.state.v1[b];
		v2 += record.state.v2[b];
	}
	if (useAccurateRip) {
		ARDisc disc;
		const uint32 cddb = CddbIdOf(offsets, record.firstTrack, record.firstTrack + tracks - 1);
		if (FetchAccurateRip(offsets, record.firstTrack, cddb, disc) == B_OK) {
			outcome.asked = true;
			int32 version = 0;
			const int32 confidence = AccurateRipMatch(disc, number, v1, v2, version);
			if (confidence >= 0) {
				outcome.verified = true;
				outcome.confidence = confidence;
				outcome.by = "AccurateRip";
				return outcome;
			}
		}
	}
	// CTDB's checksums of the first and last track aren't plain ones, so those can't be asked
	if (useCTDB && !record.firstOnDisc && !record.lastOnDisc) {
		CTDBDisc ctdb;
		if (FetchCTDB(offsets, record.firstTrack, ctdb) == B_OK) {
			outcome.asked = true;
			const int32 confidence = CTDBMatch(ctdb, number, TrackCRC(record.state));
			if (confidence >= 0) {
				outcome.verified = true;
				outcome.confidence = confidence;
				outcome.by = "CTDB";
			}
		}
	}
	return outcome;
}


void
MarkRecordVerified(const TrackRecord& record, const RecheckOutcome& outcome)
{
	for (const auto& saved : record.files) {
		BNode node(saved.second.String());
		if (node.InitCheck() != B_OK)
			continue;
		auto text = [&](const char* name, const char* value) {
			BString string(value);
			node.WriteAttrString(name, &string);
		};
		text("Rip:Check", "Verified later");
		const bool accurate = outcome.by == "AccurateRip";
		text(accurate ? "Rip:AccurateRip" : "Rip:CTDB", "Verified");
		node.WriteAttr(accurate ? "Rip:AccurateRipConfidence" : "Rip:CTDBConfidence", B_INT32_TYPE,
			0, &outcome.confidence, sizeof(outcome.confidence));
	}
}
