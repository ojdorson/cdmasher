#include "DiscAdvice.h"


static Advice
Make(AdviceKind kind, std::vector<AdviceAction> actions, bool more = false)
{
	Advice advice;
	advice.kind = kind;
	advice.actions = actions;
	advice.more = more;
	return advice;
}


ChainStep
ChainNextStep(bool driveHadReadIt, bool databaseKnowsDisc, bool justReadCarefully)
{
	const bool recover = !driveHadReadIt && databaseKnowsDisc;
	if (justReadCarefully)
		return recover ? CHAIN_RECOVER : CHAIN_END;
	return recover ? CHAIN_RECOVER : CHAIN_CAREFUL;
}


Advice
ChooseAdvice(const AdviceFacts& f)
{
	if (f.afterRip) {
		if (f.failedEncodes > 0)
			return Make(ADVICE_ENCODE_FAILED, { ACTION_RETRY_ENCODES });
		const int unverified = f.ripped - f.verified;
		if (unverified <= 0 && f.uncertain == 0)
			return Advice();

		// nothing to check against: errors in the reading are the only thing left to tell
		const bool noMatch = f.nothingMatched || !f.databasesKnowDisc;
		if (noMatch && f.uncertain == 0) {
			if (!f.databasesAsked)
				return Advice();
			if (f.carefulDone)
				return Make(ADVICE_READ_WITHOUT_ERRORS, {});
			return Make(ADVICE_UNCHECKED, { ACTION_CHECK_CAREFUL });
		}

		// the drive that just read it is the only one left: Recover is the next step
		if (f.canRecover && f.freeDrives == 0)
			return Make(ADVICE_RECOVER, { ACTION_RECOVER });
		std::vector<AdviceAction> actions;
		if (f.canRedo)
			actions.push_back(ACTION_REDO_PROBLEM);
		if (f.freeDrives > 0)
			actions.push_back(ACTION_ANOTHER_DRIVE);
		if (actions.empty())
			return Make(ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER }, true);
		return Make(f.uncertain > 0 ? ADVICE_UNCERTAIN : ADVICE_UNVERIFIED_REST_OK, actions);
	}

	// a disc that is going in
	if (f.noted > 0) {
		// notes are only a memory of an earlier try: say nothing until the output folders have
		// been looked at, so notes whose files are gone can't pass as the state of your library
		if (!f.libraryChecked)
			return Advice();
		if (f.inLibrary == 0)
			return Make(ADVICE_NOTES_FILES_GONE, { ACTION_RIP_WHOLE });
		if (!f.thisDriveTried)
			return Make(ADVICE_NOTES_NEW_DRIVE, { ACTION_TRY_HERE }, true);
		std::vector<AdviceAction> actions;
		if (!f.thisDriveCareful)
			actions.push_back(ACTION_TRY_CAREFUL_HERE);
		if (f.freeDrives > 0)
			actions.push_back(ACTION_ANOTHER_DRIVE);
		else if (f.thisDriveCareful && !f.thisDriveRecovered)
			actions.push_back(ACTION_RECOVER);
		if (actions.empty())
			return Make(ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER }, true);
		return Make(ADVICE_NOTES_THIS_TRIED, actions, true);
	}
	if (f.libraryChecked && f.inLibrary > 0) {
		std::vector<AdviceAction> folder;
		if (f.hasFolder)
			folder.push_back(ACTION_SHOW_FOLDER);
		if (f.inLibrary < f.totalTracks) {
			std::vector<AdviceAction> actions = { ACTION_RIP_MISSING };
			actions.insert(actions.end(), folder.begin(), folder.end());
			return Make(ADVICE_LIBRARY_TRACKS_MISSING, actions);
		}
		if (f.libraryGood < f.totalTracks && f.missingFormats == 0) {
			std::vector<AdviceAction> actions = { ACTION_RIP_UNVERIFIED };
			actions.insert(actions.end(), folder.begin(), folder.end());
			return Make(ADVICE_LIBRARY_UNVERIFIED, actions);
		}
		if (f.missingFormats > 0) {
			std::vector<AdviceAction> actions = { ACTION_RIP_FORMAT };
			actions.insert(actions.end(), folder.begin(), folder.end());
			return Make(ADVICE_LIBRARY_FORMAT_MISSING, actions);
		}
		return Make(ADVICE_LIBRARY_COMPLETE, folder);
	}
	return Advice();
}
