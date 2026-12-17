# Before a build goes to anyone

Run on the Haiku machine, with CD Masher closed unless a step says otherwise.

## Automatic

1. `sh tools/recovertest/run.sh` must print "all passed". It tries how Recover decides what
   several drives' readings add up to (a right reading among wrong ones, every drive wrong
   alike, doubts in two drives) without a drive.
2. `make` with no errors. Look at the output for the word "error", not only at its end.
3. `tools/hey-test-rip.sh` and `tools/hey-test-retry.sh` pass.

## With discs (one or two drives is enough, then all of them for the last item)

4. A disc every track of which verifies: status shows AccurateRip and CTDB checkmarks, no
   strip, no banner.
5. A disc with unverified tracks (one drive misreads some): after the rip, the strip offers
   what is left to try. Take the disc to another drive: the banner appears there with
   "Try in this drive", and tracks that drive reads right verify without a vote. The log says
   how each was decided.
6. Rip only some tracks of a disc whose other tracks verify, and have them miss: they are
   in doubt (strip and notes), not "another pressing".
7. Eject another drive while a finished tab is showing: its checkmarks stay.
8a. Stop and eject a struggling drive's disc, then put the disc in another drive: the first tab
    clears (no ghost album, no old statuses).
8. Switch tabs while a strip is up, then back: no strip is left over from a disc that went.
9. A disc already in the library: the strip says what is there, by format; Trash doesn't count.
10. A single or a promo: the match is marked as a guess, Source > Search by name finds it,
    and the covers shown are its own.
11. All drives at once: no ripped file is lost, every log is complete.
