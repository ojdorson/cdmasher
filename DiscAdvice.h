#ifndef DISC_ADVICE_H
#define DISC_ADVICE_H


#include <string>
#include <vector>


// What the one strip on a disc's tab says, chosen from the facts about the disc. This decides
// which message and which buttons only; the wording is made where the window is. It has no
// window or drive in it, so every case can be tried with the test in tools/advicetest.

struct AdviceFacts {
	// the disc, and the moment
	bool	afterRip = false;			// a rip of it just ended on this tab
	int		totalTracks = 0;

	// the library (a disc that is going in)
	bool	libraryChecked = false;
	int		inLibrary = 0;				// tracks found, in any format
	int		libraryGood = 0;			// tracks there and verified in every ticked format
	int		missingFormats = 0;			// ticked formats with no file at all
	bool	hasFolder = false;

	// what was learned about tracks that didn't verify
	int		noted = 0;					// tracks with notes
	int		drivesTried = 0;
	bool	thisDriveTried = false;
	bool	thisDriveCareful = false;	// this drive has read it carefully, or recovered it
	bool	thisDriveRecovered = false;
	int		freeDrives = 0;				// idle drives that haven't tried and could take the disc
	bool	everyDriveTried = false;	// no drive is left to try

	// the rip that just ended
	int		ripped = 0;
	int		verified = 0;				// of those, verified
	bool	restOfDiscVerified = false;	// the rest of the disc is known to verify
	bool	databasesKnowDisc = true;	// AccurateRip or CTDB has entries for it
	bool	databasesAsked = true;		// a lookup was made (it isn't turned off)
	bool	databasesAnswered = true;	// and at least one answered, with entries or without
	bool	nothingMatched = false;		// none matched, with nothing known of the pressing
	int		uncertain = 0;				// tracks the careful reads disagreed on
	int		failedEncodes = 0;
	bool	canRecover = false;			// Recover is still to be offered
	bool	canRedo = false;			// a careful read of the tracks in doubt can be offered
	bool	carefulDone = false;		// the rip that ended was a careful one
};


enum AdviceKind {
	ADVICE_NONE = 0,
	// a disc that is going in
	ADVICE_LIBRARY_COMPLETE,
	ADVICE_LIBRARY_FORMAT_MISSING,
	ADVICE_LIBRARY_TRACKS_MISSING,
	ADVICE_LIBRARY_UNVERIFIED,		// in the library, not verified, no notes about it
	ADVICE_NOTES_FILES_GONE,
	ADVICE_NOTES_NEW_DRIVE,
	ADVICE_NOTES_THIS_TRIED,
	// a rip that just ended
	ADVICE_ENCODE_FAILED,
	ADVICE_UNCERTAIN,
	ADVICE_UNVERIFIED_REST_OK,
	ADVICE_RECOVER,
	ADVICE_READ_WITHOUT_ERRORS,		// no database to check against; careful reads agreed
	ADVICE_UNCHECKED,				// no database to check against; read plainly, no errors
	// either
	ADVICE_BEST_WE_COULD_DO
};


enum AdviceAction {
	ACTION_TRY_HERE = 0,
	ACTION_TRY_CAREFUL_HERE,	// this drive has only read it plainly
	ACTION_CHECK_CAREFUL,		// the whole disc, read carefully
	ACTION_ANOTHER_DRIVE,
	ACTION_SHOW_FOLDER,
	ACTION_RIP_MISSING,			// the tracks the library lacks
	ACTION_RIP_FORMAT,			// the whole disc, for a format that isn't there
	ACTION_RIP_UNVERIFIED,
	ACTION_RIP_WHOLE,
	ACTION_REDO_PROBLEM,		// careful read of the tracks in doubt
	ACTION_RECOVER,
	ACTION_RETRY_ENCODES
};


struct Advice {
	AdviceKind					kind = ADVICE_NONE;
	std::vector<AdviceAction>	actions;	// in the order of the buttons
	bool						more = false;	// the More menu, and so a strip
};


Advice ChooseAdvice(const AdviceFacts& facts);

// A disc being tried in a drive: what follows the read that just ended. A drive that has not
// read the disc before, and a database that knows it, go from the plain read straight into
// Recover: it stops early when the first pass already matches, and it can verify what a
// careful read can only flag. Without a database a careful read is the only check there is,
// then the chain ends. A drive that already read the disc stops after the careful read: it
// would reread the sectors the same way. The strip then offers another drive.
enum ChainStep {
	CHAIN_END = 0,
	CHAIN_CAREFUL,
	CHAIN_RECOVER
};
ChainStep ChainNextStep(bool driveHadReadIt, bool databaseKnowsDisc, bool justReadCarefully);


#endif
