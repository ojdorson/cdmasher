# Before a build goes to anyone

Run on the Haiku machine, with CD Masher closed unless a step says otherwise.

## Automatic

0. `sh tools/advicetest/run.sh` must print "all passed" (what each strip says and offers,
   including the one-drive cases).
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

## The recover chain and one-drive cases (added with the advice rework)

12. A plain read that has read trouble on a track no database vouches for: a careful read of
    just those tracks starts by itself, with no click and whatever the number of tracks.
13. A track that reads cleanly but misses the database, on a disc where most of the disc
    verified: one careful read starts by itself (as before); when most of the disc misses, it
    doesn't.
14. After a careful read that still doesn't verify, with another drive free: the strip offers
    "Another drive" (no Recover button). With only one drive: it offers Recover instead, and
    after Recover says "the best we could do".
15. "Try in this drive" in a new drive: a plain read of the noted tracks first. Tracks that
    verify are accepted and nothing more runs on them; the rest get a careful read and then
    Recover by themselves, with the saved readings of the other drives.
16. Re-insert a disc that has notes, in a drive that read it plainly only: "Try careful
    reading here" is offered. After a careful read there: "Another drive", or Recover when it
    is the only drive.
17. A disc no database knows, read plainly without errors: "No database... The drive reported
    no errors" with "Check by careful reading"; after that read, "Read without errors". With
    errors: another drive is offered until none is left, then "the best we could do".
18. The struggling strip's button reads "Stop and try another drive"; the disc ejects and the
    next drive offers to try the tracks.
19. With one drive only: no "Another drive" button, no "N drives haven't yet" text, drive menu
    and tabs make sense, monitor and desktop replicants show one drive.
