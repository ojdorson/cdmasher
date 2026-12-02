#include "TagCheck.h"

#include <Message.h>

#include <time.h>

#include "TagSync.h"


int32
TagCheckThread(void* data)
{
	TagCheckRequest* request = static_cast<TagCheckRequest*>(data);
	const time_t started = time(NULL);
	const bigtime_t deadline = system_time() + 120 * 1000000LL;

	std::vector<BString> paths;
	int32 scanned = 0;
	for (const BString& folder : request->folders) {
		FindEditedAttributes(folder.String(), request->since, started - request->minAge,
			deadline, *request->cancel, paths, scanned);
	}

	int32 differing = 0, updated = 0, failed = 0;
	for (const BString& path : paths) {
		if (*request->cancel || system_time() > deadline)
			break;
		BString changed, error;
		TagSyncResult result = SyncTags(path.String(), request->apply, changed, error);
		if (result == TAGS_DIFFER)
			differing++;
		else if (result == TAGS_UPDATED)
			updated++;
		else if (result == TAGS_FAILED)
			failed++;
	}

	BMessage done(kMsgTagCheckDone);
	done.AddInt32("scanned", scanned);
	done.AddInt32("candidates", paths.size());
	done.AddInt32("differing", differing);
	done.AddInt32("updated", updated);
	done.AddInt32("failed", failed);
	// files too new to look at weren't checked, so the next check begins before them
	done.AddInt64("started", started - request->minAge);
	// out of time counts as unfinished, so the next launch looks again
	done.AddBool("canceled", *request->cancel || system_time() > deadline);
	request->target.SendMessage(&done);
	delete request;
	return 0;
}
