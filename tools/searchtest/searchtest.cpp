// Asks MusicBrainz for the short disc used when this search was written (a two-track single)
// and checks the rows say what the release says, and that the right release fits the disc.
// It uses the live service, so it needs the network and can fail when MusicBrainz is busy.
// Build and run with run.sh, after make, on Haiku.

#include "Lookup.h"

#include <stdio.h>

static int sFailed = 0;


static void
Expect(bool ok, const char* what)
{
	printf("%s  %s\n", ok ? "pass" : "FAIL", what);
	if (!ok)
		sFailed++;
}


int
main()
{
	// the disc's two tracks: 4:07.8 and 4:45.2
	const std::vector<bigtime_t> disc = { 247800000, 285200000 };
	std::vector<NameHit> hits;
	const status_t status = SearchByName("Puff Daddy", "Been Around the World", 2, disc, hits);
	Expect(status == B_OK, "the search answers");
	if (status != B_OK)
		return 1;
	printf("%d hits\n", (int)hits.size());

	const NameHit* chosen = NULL;
	int fitting = 0;
	for (const NameHit& hit : hits) {
		if (hit.fits)
			fitting++;
		if (hit.releaseID.StartsWith("e4282c06"))
			chosen = &hit;
	}
	Expect(chosen != NULL, "the release this disc belongs to is among them");
	if (chosen != NULL) {
		Expect(chosen->artist == "Puff Daddy & the Family",
			"its row shows the release's artist, not the recording's credit");
		Expect(chosen->length > 247000000 && chosen->length < 248500000,
			"its row shows the release's own track length, 4:07.8");
		Expect(chosen->fits, "and it fits the disc");
	}
	Expect(fitting > 0 && fitting < (int)hits.size(), "some fit and some don't, so a filter has work");

	printf("%s\n", sFailed == 0 ? "all passed" : "SOME FAILED");
	return sFailed == 0 ? 0 : 1;
}
