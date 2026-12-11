#ifndef UPDATE_H
#define UPDATE_H


#include <String.h>
#include <SupportDefs.h>


// Asks GitHub for the newest release of CD Masher (pre-releases count) and says whether it is
// newer than the version running. Blocks on the network, so call it from a thread of its own.
status_t CheckForUpdate(BString& tag, BString& url, bool& newer);


#endif
