# Drive calibration: measurements and plan (working file, not for release)

Measured on 2026-12-13 with raw READ CD / SET CD SPEED commands (read-only), one audio CD per
drive. Tools: `drvtest.cpp`, `drvtest2.cpp` (kept in the job dir, easy to rebuild).

| Drive | spin-up (first read after idle) | read at default "max" | explicit 24-48x | C2 | audio cache | overread past lead-out |
|---|---|---|---|---|---|---|
| HL-DT-ST GUD0N (laptop, onboard) | 3.3 s | 4.1x, 2 stalls (worst 1.4 s) | 13.7-14.0x, no stalls | accepted | none seen | refused |
| ATAPI DH16AFSH (onboard) | 1.2 s | 9.8x, 1 stall | 18.7-18.9x at 32-48x, none | accepted | none seen | refused |
| HL-DT-ST GH40L (card) | 2.4 s | 10.4x, none | 10.5x | accepted | none seen | refused |
| PLDS DH-16ACS (card) | 0.85 s | 11.1x, none | 11.8x | accepted | none seen | refused |

Findings
- The biggest win: **setting an explicit read speed**. On the two onboard drives the default
  (maximum) speed is 2-4x slower than a set 24-48x and stalls; the card drives are the same either
  way. CD Masher never sends SET CD SPEED today; libcdio-paranoia leaves the drive at its default.
  The stalls (1.1-1.6 s, several per track) in the rip logs match this.
- Every drive needs a warm-up (first read after idle takes 0.85-3.3 s). Warm-up should stay on.
- No drive returned a cached audio re-read (all re-reads took 70-275 ms): the cache-defeat tricks
  of other rippers aren't needed here. Calibration should still test, and note it.
- None can read the lead-out or lead-in (SCSI 5/21/00): a positive offset loses the last
  samples of the last track on every drive. The ripper should say so / pad.
- All four accept C2 requests. Whether the flags are reliable needs a clean disc: my sample discs
  have scuffed spots (the same sectors read differently twice, and C2 flags 90%+ of sectors on one
  area), so calibration must pick a good region or tell the person the disc is poor.
- Repeatability of the same sectors after a seek was identical on all four (healthy areas).
- Slow speeds (4-12x) were not faster/better; the figures below 16x were distorted by spin changes.

## What "Calibrate drive" should do (about a minute, needs an audio CD in that drive)
1. Offset: AccurateRip list (exists), then confirm with a short read compare (exists as the check).
2. Speed ladder: for max, 48, 40, 32, 24, 16, 12, 8x read 32 s from mid-disc after one settling
   read; score = achieved speed, reject any step with a stall (>500 ms read) or failed read; pick the
   fastest clean one. Save per drive ("read speed"), and have the ripper send SET CD SPEED
   before reading (and set it back to max after).
3. Spin-up time: measure the first read after 10 s idle; recommend warm-up if > 500 ms (all four).
4. C2: read a clean region twice; if the flags agree and the audio agrees, C2 is usable; else not.
5. Cache: re-read test; record "none" or the size (would enable a flush read in careful mode).
6. Overread: record whether lead-out reads work (they don't here).
7. Show a small report per drive and "Apply" it; store the profile with the drive's other
   settings (offset, warm-up, eject, name). Re-run after a firmware change (firmware is recorded).

Not built yet: the speed setting in the ripper and the calibration UI. Needs OJ's go-ahead on
the design; the speed setting alone is a safe, measurable win and is the first thing I'd build.

## Built (Dec 13)
- `DriveCalibration.cpp`: the ladder test described above, also stopping the disc to time the
  wake-up (warm-up is switched on when it takes over 0.5 s) and checking the choice on a second
  stretch of the disc. Preferences > Drive has "Read speed" (default or 4-48x) and "Calibrate
  this drive". The ripper sets the speed before reading and puts the drive back after.
- Results with the command-line copy of the same code on the Dell:
  GUD0N 24x (14x), DH16AFSH 24x (14x; 32x was fast but failed the second-stretch check),
  GH40L 16x (10x), DH-16ACS 16x (12x); all wake in 2-2.4 s, so warm-up on; no cache; no overread.
  Only GUD0N's was saved in the app (through the UI). Rip at 24x on GUD0N: 2 tracks, AccurateRip and
  CTDB verified, no stalls.
- Haiku lost a disc once after calibration code ran, so the thread re-mounts it (and cycles the
  tray if needed) when it is done.

## Several drives at once (Dec 13, read-only test, each set to 24x)
Same stretch of disc, drives alone and together:

| Mode | laptop (internal) | Top (internal) | Middle (card) | Bottom (card) |
|---|---|---|---|---|
| alone | 3.0x (new disc) | 11.7x | 11.1x | 11.7x |
| both internal | 5.3x | 5.4x | | |
| both on the card | | | 11.0x | 11.0x |
| one internal + one card | 5.4x | | 11.0x | |
| all four | 4.6x | 4.6x | 11.0x | 11.3x |

- The two internal drives together get about one drive's speed (5.3 + 5.4 ~ 11): they share
  something on that controller / SCSI bus. The card drives don't slow each other or the
  internal ones. Not tested with more than two on the card.
- The laptop drive alone read at only 3.0x on this disc (14x on another earlier).
- Likely suspect, unproven: the kernel's "S/G-entry above high address" path, which copies
  data through bounce buffers on that bus. Moving the optical drives to the card is the fix to try.

## Recovery (phase 1, 2026-12-14)
Recover.{h,cpp}: after a careful rip leaves a track unmatched by AccurateRip, the alert offers "Recover (N)".
The job (job.recover) rereads the track 3 times at the rip speed, pools every frame as the drive returned it,
then rereads each frame in doubt 10 times per round at 4x (after a read far away), up to 3 rounds. Between
rounds it tries every combination of the readings seen (at most 4M) against the track's AccurateRip checksums
(v1/v2 are sums per sample, so a combination costs two additions); a match is kept, otherwise each frame gets
its most often seen reading and the track stays uncertain. Tested with a simulated drive (offsets 0, 37, -29, 5;
frames wrong 60-90% of the time recover, 97% does not); not yet on the real Backwoods disc.
Phase 2: pool frames across drives (needs the offset-aligned sample space) and the hand-off between tabs.

Recovery, 2026-12-14 revision: the first version gave up at 160 sectors in doubt, so Backwoods (176-201) never got a
reread. Now: up to 1500 sectors, rereads in runs of 12 frames (6 reads each after a far read, at 4x), up to 12 rounds or
10 minutes; a sector is settled when one reading has 3+ votes and twice the next; the AccurateRip search only varies the
unsettled ones. Simulated 200-frame stretches wrong 50-70% of the time recover. Track selection: grey checks = chosen by
default (TrackSelection.h rules, tested standalone), Shift range, Command/Control toggle, right-click menu, Disc > Select all tracks.

Phase 2, 2026-12-14: other-drive merge. Recover.{h,cpp} now pool in two layers: raw frames per drive (offset-agnostic voting),
then AlignedPool = the track's own sectors (a sector with an offset remainder spans two frames; candidates are the pairs seen,
counted by the weaker half). An unmatched recovery saves its AlignedPool to ~/config/cache/CDMasher/merge/<disc id>/t<track>/<drive tag>.pool;
the next recovery of that track loads the other drives' pools, votes across all drives and searches the AccurateRip checksums
over the sectors still unsettled. A match deletes the folder. UI: after a failed recovery, with another drive and
fewer drives tried than drives present, the alert offers "Eject and try another drive"; PanelShared::merge remembers disc and
tracks; a panel whose drive gets that disc asks "Read ... here too?" (not the drive that read it last), then runs the recovery job.
Simulated: drive A (offset +37, 41 sectors always garbage) fails alone; drive B (offset -29, other 41 sectors garbage) with A's pool
reproduces the audio exactly. Not run on real drives yet. Pool files are not cleaned up when a merge is abandoned.

Compact records (2026-12-14, 1.0~beta2-41): after a recovery that doesn't match, CD Masher keeps ~/config/settings/CDMasher/unverified/<disc id>/t<track>.rec
(Record.{h,cpp}): per sector a CRC-32 and the sector's share of both AccurateRip checksums plus how many reads backed it (13 bytes), and the
full readings (up to 4) of the sectors still in doubt; the audio for the rest comes from the saved lossless copy (paths are in the record), decoded
with ffmpeg when a later try starts. The TOC, drives tried, copy number and dates are in it too. One record merges every drive's reads (counts add). A match
deletes it. Old whole-track .pool files in cache/CDMasher/merge are still read once and then removed when the record is written. Tested with the
simulated drives (record saved, loaded, and used by a second drive to reproduce the audio exactly); 600 sectors with 41 in doubt = 390 KB.
Next: Rip:TOC attribute + tag at rip time, the banner on insertion, copy label, one-year retention prompt, re-check from the signatures.

Rip:TOC and drives agree (2026-12-14, 1.0~beta2-42): every file gets Rip:TOC (first track, then the lead-out and each track's start frame as the rip had them, colon separated) as an
attribute and, with "additional tags" on, a CDMASHER_TOC tag, so a track can be re-checked against AccurateRip/CTDB later and the layout survives a copy off BFS. When
a recovery ends with no sector in doubt and at least 3 drives of at least 2 makes (MakerOf in Ripper.cpp: LG incl. hp, TSST, Optiarc, LiteOn incl. PLDS/ATAPI/ASUS) have read it, the track is
marked "Drives agree (N)" (Rip:DrivesAgree, Rip:Check = Drives agree) instead of uncertain. No new prompts: it only arises from the merge flow, which only starts after trouble.

## To do (2026-12-15)
- Redesign the calibration routine (it measures one drive at a time).
- Add an all-drives-at-once system test: read every loaded drive together for about two minutes with per-command timing; report speed per drive, longest stall, and whether drives hold each other back (lockstep rates, shared stalls). Method: ahci-report/overnight/mr.cpp.
