// Tries what the drive log says a drive did with a disc, from sample log text.
// Build and run with run.sh, on Haiku.

#include "../../DriveLog.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

static int sFailed = 0;


static void
Expect(bool got, bool want, const char* what)
{
	printf("%s  %s\n", got == want ? "pass" : "FAIL", what);
	if (got != want)
		sFailed++;
}


static time_t
At(int year, int month, int day)
{
	struct tm when = {};
	when.tm_year = year - 1900;
	when.tm_mon = month - 1;
	when.tm_mday = day;
	when.tm_isdst = -1;
	return mktime(&when);
}


int
main()
{
	const BString log(
		"2026-12-17T10:04:00\trip\tdrive=Drive A, firmware 1\tcareful=no\tdisc=DISC1\tresult=done\n"
		"2026-12-17T10:30:00\trip\tdrive=Drive A, firmware 1\tcareful=yes\tdisc=DISC1\tresult=done\n"
		"2026-12-17T11:00:00\trip\tdrive=Drive B, firmware 2\tcareful=no\tdisc=DISC1\tresult=done\n"
		"2026-12-17T12:00:00\trip\tdrive=Drive C, firmware 3\tcareful=yes\trecover=yes\tdisc=DISC1\n"
		"2026-12-17T12:30:00\trip\tdrive=Drive D, firmware 4\tcareful=yes\tdisc=DISC2\n"
		"2026-12-17T12:40:00\terror handling\tdrive=Drive B, firmware 2\ttrack=3\tdisc=DISC1\n");
	bool careful, recovered;
	const time_t early = At(2026, 12, 1);

	ParseDriveHistory(log, "DISC1", "Drive A", early, careful, recovered);
	Expect(careful, true, "a careful rip counts, whatever came before");
	Expect(recovered, false, "a careful rip is not a Recover");

	ParseDriveHistory(log, "DISC1", "Drive B", early, careful, recovered);
	Expect(careful, false, "a drive that only read plainly has not been careful");
	Expect(recovered, false, "and has not recovered");

	ParseDriveHistory(log, "DISC1", "Drive C", early, careful, recovered);
	Expect(careful && recovered, true, "a Recover counts as careful and as recovered");

	ParseDriveHistory(log, "DISC1", "Drive D", early, careful, recovered);
	Expect(careful, false, "another disc's rip is not this disc's");

	ParseDriveHistory(log, "DISC1", "Drive Z", early, careful, recovered);
	Expect(careful, false, "a drive that never read it");

	ParseDriveHistory(log, "DISC1", "Drive A", At(2026, 12, 18), careful, recovered);
	Expect(careful, false, "tries before the notes began don't count");

	ParseDriveHistory(log, "DISC1", "Drive A, firmware 1", early, careful, recovered);
	Expect(careful, false, "the model is compared without its firmware, so with it nothing matches");

	ParseDriveHistory(BString(""), "DISC1", "Drive A", early, careful, recovered);
	Expect(careful || recovered, false, "an empty log");

	printf("%s\n", sFailed == 0 ? "all passed" : "SOME FAILED");
	return sFailed == 0 ? 0 : 1;
}
