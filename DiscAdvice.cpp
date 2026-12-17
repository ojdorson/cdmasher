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


static bool
NothingLeftToTry(const AdviceFacts& f)
{
	return f.everyDriveTried || (f.thisDriveTried && f.freeDrives == 0);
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
		if (f.uncertain > 0) {
			if (NothingLeftToTry(f))
				return Make(ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER }, true);
			std::vector<AdviceAction> actions;
			if (f.canRedo)
				actions.push_back(ACTION_REDO_PROBLEM);
			if (f.freeDrives > 0)
				actions.push_back(ACTION_ANOTHER_DRIVE);
			return Make(ADVICE_UNCERTAIN, actions);
		}
		if (f.restOfDiscVerified || f.noted > 0) {
			if (NothingLeftToTry(f))
				return Make(ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER }, true);
			if (f.canRecover && f.freeDrives == 0)
				return Make(ADVICE_RECOVER, { ACTION_RECOVER });
			std::vector<AdviceAction> actions;
			if (f.canRedo)
				actions.push_back(ACTION_REDO_PROBLEM);
			if (f.freeDrives > 0)
				actions.push_back(ACTION_ANOTHER_DRIVE);
			return Make(ADVICE_UNVERIFIED_REST_OK, actions);
		}
		if (!f.databasesKnowDisc)
			return Make(ADVICE_NO_DATABASE, {});
		if (f.nothingMatched)
			return Make(ADVICE_PRESSING_UNKNOWN, { ACTION_SEARCH_NAME });
		return Advice();
	}

	// a disc that is going in
	if (f.noted > 0) {
		if (f.libraryChecked && f.inLibrary == 0)
			return Make(ADVICE_NOTES_FILES_GONE, { ACTION_RIP_WHOLE });
		if (f.everyDriveTried)
			return Make(ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER }, true);
		if (f.thisDriveTried) {
			if (f.freeDrives == 0)
				return Make(ADVICE_BEST_WE_COULD_DO, { ACTION_SHOW_FOLDER }, true);
			return Make(ADVICE_NOTES_THIS_TRIED, { ACTION_ANOTHER_DRIVE }, true);
		}
		return Make(ADVICE_NOTES_NEW_DRIVE, { ACTION_TRY_HERE }, true);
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
