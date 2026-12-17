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
		f.thisDriveTried = true;
		Expect(f, ADVICE_NOTES_THIS_TRIED, { ACTION_ANOTHER_DRIVE },
			"notes, this drive has tried, others are free: another drive");
		f.freeDrives = 0;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"notes, this drive tried, none free: the best we could do");
		f.thisDriveTried = false; f.everyDriveTried = true;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"every drive has tried: the best we could do");
		f.everyDriveTried = false; f.thisDriveTried = true; f.freeDrives = 1; f.inLibrary = 0;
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
		f.freeDrives = 0; f.canRecover = true;
		Expect(f, ADVICE_RECOVER, { ACTION_RECOVER }, "only one drive: Recover");
		f.canRecover = false; f.thisDriveTried = true;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"nothing left to try after this rip");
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
		Expect(f, ADVICE_PRESSING_UNKNOWN, { ACTION_SEARCH_NAME },
			"nothing matched, first time: probably another pressing");
		f.databasesKnowDisc = false;
		Expect(f, ADVICE_NO_DATABASE, {}, "no database knows the disc");
	}
	{
		AdviceFacts f = Disc();
		f.afterRip = true; f.ripped = 16; f.verified = 13; f.uncertain = 3;
		f.freeDrives = 2; f.canRedo = true;
		Expect(f, ADVICE_UNCERTAIN, { ACTION_REDO_PROBLEM, ACTION_ANOTHER_DRIVE },
			"the careful reads disagreed");
		f.freeDrives = 0; f.thisDriveTried = true;
		Expect(f, ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER },
			"uncertain, nothing left to try");
	}

	printf("%s\n", sFailed == 0 ? "all passed" : "SOME FAILED");
	return sFailed == 0 ? 0 : 1;
}
