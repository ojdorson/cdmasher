// Tries every case of what a disc's strip says, from the facts, with no window or drive.
// Build and run with run.sh.

#include "../../DiscAdvice.cpp"

#include <stdio.h>

static int sFailed = 0;


static void
Expect(const AdviceFacts& facts, AdviceKind kind, std::vector<AdviceAction> actions,
	const char* what)
{
	const Advice advice = ChooseAdvice(facts);
	const bool ok = advice.kind == kind && advice.actions == actions;
	printf("%s  %s\n", ok ? "pass" : "FAIL", what);
	if (!ok) {
		printf("      got kind %d, %d actions\n", (int)advice.kind, (int)advice.actions.size());
		sFailed++;
	}
}


static void
Expect(bool got, bool want, const char* what)
{
	printf("%s  %s\n", got == want ? "pass" : "FAIL", what);
	if (got != want)
		sFailed++;
}


static AdviceFacts
Disc(int tracks = 16)
{
	AdviceFacts f;
	f.totalTracks = tracks;
	return f;
}


int
main()
{
	// ---- a disc going in
	Expect(Disc(), ADVICE_NONE, {}, "never seen: no strip");

	{
		AdviceFacts f = Disc();
		f.libraryChecked = true; f.inLibrary = 16; f.libraryGood = 16; f.hasFolder = true;
		Expect(f, ADVICE_LIBRARY_COMPLETE, { ACTION_SHOW_FOLDER },
			"in the library, all verified, every format");
		f.missingFormats = 1;
		Expect(f, ADVICE_LIBRARY_FORMAT_MISSING, { ACTION_RIP_FORMAT, ACTION_SHOW_FOLDER },
			"all verified, a ticked format missing");
		f.missingFormats = 0; f.inLibrary = 12; f.libraryGood = 12;
		Expect(f, ADVICE_LIBRARY_TRACKS_MISSING, { ACTION_RIP_MISSING, ACTION_SHOW_FOLDER },
			"some tracks missing from the library");
		f.inLibrary = 16; f.libraryGood = 12;
		Expect(f, ADVICE_LIBRARY_UNVERIFIED, { ACTION_RIP_UNVERIFIED, ACTION_SHOW_FOLDER },
			"in the library, some unverified, no notes");
	}

	{
		AdviceFacts f = Disc();
		f.libraryChecked = true; f.inLibrary = 12; f.libraryGood = 12;
		f.noted = 4; f.drivesTried = 3; f.freeDrives = 2;
		Expect(f, ADVICE_NOTES_NEW_DRIVE, { ACTION_TRY_HERE },
			"notes, this drive hasn't tried: try it here");
		f.thisDriveTried = true; f.thisDriveCareful = true;
		Expect(f, ADVICE_NOTES_THIS_TRIED, { ACTION_ANOTHER_DRIVE },
			"notes, this drive has tried carefully, others are free: another drive");
		f.thisDriveCareful = false;
		Expect(f, ADVICE_NOTES_THIS_TRIED, { ACTION_TRY_CAREFUL_HERE, ACTION_ANOTHER_DRIVE },
			"notes, this drive has only read plainly: careful here, or another drive");
		f.thisDriveCareful = true; f.freeDrives = 0;
		Expect(f, ADVICE_NOTES_THIS_TRIED, { ACTION_RECOVER },
			"notes, the only drive, careful done: Recover");
		f.thisDriveRecovered = true;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"notes, the only drive, Recover done: the best we could do");
		f.thisDriveCareful = false; f.thisDriveRecovered = false;
		Expect(f, ADVICE_NOTES_THIS_TRIED, { ACTION_TRY_CAREFUL_HERE },
			"notes, the only drive, plain only: careful here");
		f.thisDriveTried = false; f.thisDriveCareful = false; f.everyDriveTried = true;
		f.freeDrives = 0;
		Expect(f, ADVICE_NOTES_NEW_DRIVE, { ACTION_TRY_HERE },
			"notes, this drive hasn't tried: try it here whatever the others did");
		f.everyDriveTried = false; f.thisDriveTried = true; f.thisDriveCareful = true;
		f.freeDrives = 1; f.inLibrary = 0;
		Expect(f, ADVICE_NOTES_FILES_GONE, { ACTION_RIP_WHOLE },
			"notes, but the files are gone from the library");
	}

	// ---- a rip that just ended
	{
		AdviceFacts f = Disc();
		f.afterRip = true; f.ripped = 16; f.verified = 16;
		Expect(f, ADVICE_NONE, {}, "everything verified: no strip");
		f.failedEncodes = 2;
		Expect(f, ADVICE_ENCODE_FAILED, { ACTION_RETRY_ENCODES }, "an encode failed");
	}
	{
		AdviceFacts f = Disc();
		f.afterRip = true; f.ripped = 16; f.verified = 12; f.restOfDiscVerified = true;
		f.freeDrives = 3; f.canRedo = true;
		Expect(f, ADVICE_UNVERIFIED_REST_OK, { ACTION_REDO_PROBLEM, ACTION_ANOTHER_DRIVE },
			"some unverified, the rest verified, drives free");
		f.freeDrives = 0; f.canRecover = true; f.thisDriveTried = true;
		Expect(f, ADVICE_RECOVER, { ACTION_RECOVER },
			"only one drive, even after its rip saved records: Recover");
		f.canRecover = false; f.canRedo = false;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"nothing left to try after this rip");
		f.canRedo = true;
		Expect(f, ADVICE_UNVERIFIED_REST_OK, { ACTION_REDO_PROBLEM },
			"only one drive, a careful read still to offer");
	}
	{
		// a few tracks ripped alone from a disc the library knows: in doubt, not another pressing
		AdviceFacts f = Disc();
		f.afterRip = true; f.ripped = 5; f.verified = 1; f.restOfDiscVerified = true;
		f.nothingMatched = false; f.freeDrives = 2; f.canRedo = true;
		Expect(f, ADVICE_UNVERIFIED_REST_OK, { ACTION_REDO_PROBLEM, ACTION_ANOTHER_DRIVE },
			"a partial rip of a known disc offers something");
	}
	{
		// after a Recover, with other drives free and no careful redo to offer: only the drive
		AdviceFacts f = Disc();
		f.afterRip = true; f.ripped = 4; f.verified = 0; f.noted = 4; f.thisDriveTried = true;
		f.freeDrives = 2; f.canRedo = false;
		Expect(f, ADVICE_UNVERIFIED_REST_OK, { ACTION_ANOTHER_DRIVE },
			"after Recover with drives free: another drive only");
	}
	{
		AdviceFacts f = Disc();
		f.afterRip = true; f.ripped = 16; f.verified = 0; f.nothingMatched = true;
		Expect(f, ADVICE_UNCHECKED, { ACTION_CHECK_CAREFUL },
			"nothing matched, plain read, no errors: offer a careful check");
		f.carefulDone = true;
		Expect(f, ADVICE_READ_WITHOUT_ERRORS, {}, "nothing matched, careful read agreed");
		f.carefulDone = false; f.nothingMatched = false; f.databasesKnowDisc = false;
		Expect(f, ADVICE_UNCHECKED, { ACTION_CHECK_CAREFUL },
			"no database knows the disc, plain read, no errors");
		f.carefulDone = true;
		Expect(f, ADVICE_READ_WITHOUT_ERRORS, {}, "no database, careful read agreed");
		f.databasesAsked = false; f.databasesAnswered = false; f.carefulDone = false;
		Expect(f, ADVICE_NONE, {}, "verification turned off: nothing to say about the lack of a database");
		f.databasesAsked = true;
		Expect(f, ADVICE_UNCHECKED, { ACTION_CHECK_CAREFUL },
			"the lookup failed: same offer, said differently");
		f.databasesAsked = true; f.databasesAnswered = true; f.carefulDone = true;
		// errors with nothing to check against: another drive, until none is left
		f.uncertain = 2; f.freeDrives = 2;
		Expect(f, ADVICE_UNCERTAIN, { ACTION_ANOTHER_DRIVE },
			"no database, read with errors: another drive");
		f.freeDrives = 0; f.thisDriveTried = true;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"no database, read with errors, no drive left: the best we could do");
	}
	{
		AdviceFacts f = Disc();
		f.afterRip = true; f.ripped = 16; f.verified = 13; f.uncertain = 3;
		f.freeDrives = 2; f.canRedo = true;
		Expect(f, ADVICE_UNCERTAIN, { ACTION_REDO_PROBLEM, ACTION_ANOTHER_DRIVE },
			"the careful reads disagreed");
		f.freeDrives = 0; f.thisDriveTried = true; f.canRedo = false;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"uncertain, nothing left to try");
		f.canRecover = true;
		Expect(f, ADVICE_RECOVER, { ACTION_RECOVER }, "uncertain, the only drive: Recover");
	}
	{
		auto step = [](bool had, bool known, bool careful, ChainStep want, const char* what) {
			Expect(ChainNextStep(had, known, careful) == want, true, what);
		};
		step(false, true, false, CHAIN_RECOVER, "new drive, database knows it: plain, then Recover");
		step(false, true, true, CHAIN_RECOVER, "new drive, database knows it, after careful: Recover");
		step(false, false, false, CHAIN_CAREFUL, "new drive, no database: plain, then careful");
		step(false, false, true, CHAIN_END, "new drive, no database, after careful: done");
		step(true, true, false, CHAIN_CAREFUL, "a drive that has read it: plain, then careful");
		step(true, true, true, CHAIN_END, "a drive that has read it stops after careful");
		step(true, false, false, CHAIN_CAREFUL, "a drive that has read it, no database: careful");
	}

	printf("%s\n", sFailed == 0 ? "all passed" : "SOME FAILED");
	return sFailed == 0 ? 0 : 1;
}
