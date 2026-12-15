#ifndef RECORD_CHECK_H
#define RECORD_CHECK_H


#include "Record.h"


struct RecheckOutcome {
	bool	asked = false;		// at least one database answered
	bool	verified = false;
	int32	confidence = 0;
	BString	by;					// "AccurateRip" or "CTDB"
};

// Looks the track up again, with what the record knows of the copy it keeps, and says whether it
// verifies now. No disc and no audio are needed: the sums of the sectors are in the record.
RecheckOutcome RecheckRecord(const TrackRecord& record, bool useAccurateRip, bool useCTDB);

// Writes what a later check found into the attributes of the saved files.
void MarkRecordVerified(const TrackRecord& record, const RecheckOutcome& outcome);


#endif
