#ifndef TAG_CHECK_H
#define TAG_CHECK_H


#include <Messenger.h>
#include <String.h>

#include <time.h>

#include <atomic>
#include <vector>


// The quiet check, once per launch: finds files whose attributes were edited since the last
// check, and sees whether their tags differ. It reads file information only, at low
// priority, and gives up after a couple of minutes.
// A file younger than this isn't looked at, so a rip is never picked up. Seconds.
const time_t kTagCheckMinAge = 10 * 60;

struct TagCheckRequest {
	std::vector<BString>	folders;
	time_t					since;
	bool					apply;		// update the tags rather than just count
	time_t					minAge;		// seconds a file must have existed to be looked at
	BMessenger				target;
	std::atomic<bool>*		cancel;
};

// sent to the target when done: "scanned", "candidates", "differing", "updated",
// "failed" int32, "started" time and "canceled" bool
const uint32 kMsgTagCheckDone = 'tcDn';

// Runs as a thread; takes ownership of the request.
int32 TagCheckThread(void* request);


#endif
