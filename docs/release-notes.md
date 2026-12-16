# Release notes

## 1.0 beta 2

Since beta 1:

- **Setup assistant.** It opens on first launch, and is under App > Setup assistant. It
  lists what needs setting up, says what's recommended, and either applies it or opens the
  place to choose for yourself: tools, folders, attributes, indexes, verification, drive
  offset and lookup sources. Apply all recommended also looks up your drive's offset.
- **Update check.** About once a day CD Masher asks GitHub for a newer release and shows a
  notification with a link to the download page. App > Check for updates asks right away,
  and Preferences > Lookup turns it off. Updates are never installed for you.
- **Several drives.** One tab per drive, named for its album, Alt+1 to Alt+9, a Drives menu, simultaneous rips, and calibration that can run on several drives at once. Slow or failing drives no longer stall a rip.
- **Choosing tracks.** Check boxes and a right-click menu, with Command, Control and Shift clicks.
- **Recover this track.** Combines repeated reads from every drive you have until the audio matches AccurateRip or CTDB, with CTDB-style parity repair for damage.
- **Drives agree.** Three or more drives of different makes reading identical audio mark a track verified when no database knows it.
- **Tracks that didn't verify.** Compact records kept for each one, a banner when the disc returns, a weekly re-check from the saved checksums, and a list under Library. Disc layout (TOC) is saved as `Rip:TOC` and in the tags.
- **Smarter mismatches.** A disc no database matches is noted quietly; a different pressing is redone automatically when well confirmed; AccurateRip's sector-450 checksums find a drive's offset (Preferences > Drive > Detect from a disc).
- **Another release's copy.** Replace a track that never verified with the same recording from another verified release in your library.
- **ReplayGain.** Track and album gain and peak tags in every format, plus R128 tags for Opus.
- **Glitch grading.** The report says how audible the doubtful sectors are likely to be.
- **Rip monitor.** One window, or a desktop widget, with a disc for every drive that fills as it rips, a mark for its state (done, problems, not responding, waiting, tray open, stopped, recovering), speeds, and totals. Column or Blocks layout, names on or off, a colour for each drive, and a tooltip with the time left.
- **Format row.** The lossless and lossy formats and the lossy quality are back in the main window, in one row.
- **Tabs share the strip.** Each tab gets what its label needs, longer labels are cut only when they must, discs of a set are told apart, and a tooltip names the drive.
- **A drive that struggles.** Reading below 0.3x for 45 seconds shows a strip offering to eject the disc for another drive, with a notification when you're looking elsewhere.
- **CD-Text on request.** Some drives spend 5 to 10 seconds over it, and drives on one controller wait for each other, so it is read only when chosen from the Source menu. Sources are listed best first.
- **Statuses stay.** A redo of some tracks leaves the others' status alone, and the last rip's figures stay on the tab until the next rip finishes.
- **CTDB in Recover.** Recover also compares readings with CTDB's checksum of the whole track.
- **Fixes.** The track window now saves edits and steps correctly; a track CTDB verified is no longer redone because AccurateRip disagreed; "Drives agree" doesn't verify a track CTDB has other rips of; simultaneous rips to one folder no longer remove each other's working files; ghost tabs clear when the drive says the disc is gone.
- **Clearer verdicts.** Every file records what AccurateRip and CTDB made of it: Verified, No match, Suspect, No results or Not checked. Files written earlier may say Mismatch.
- **Before the first rip**, a missing set of indexes or attributes is offered to you, so a
  rip is never left unsearchable by accident.

## 1.0 beta 1

The first public beta. Expect rough edges, and keep copies of anything you'd hate to
lose.

### Features

- Disc details from MusicBrainz, gnudb, CD-Text and Discogs, with covers from
  MusicBrainz, iTunes, Deezer, Discogs and the album folder. The sources are asked at
  the same time, and answers are kept for a day, so a disc seen again shows its albums
  at once. Discogs needs a free token from your own Discogs account (Preferences >
  Lookup has a button to get one).
- One lossless format (FLAC or Apple Lossless) and one lossy format (MP3, AAC, Ogg
  Vorbis or Opus) from a single read, or the whole disc as one FLAC file with a cue
  sheet.
- Tags, covers and Haiku file attributes, with each file checked after encoding. The
  attributes include disc and track totals, bitrate, the encoder setting, the
  MusicBrainz IDs, and how each file was ripped (`Rip:`). Each attribute can also be
  written under its Audio:/Media: twin name (Preferences > Ripping).
- Verification against AccurateRip and the CUETools Database (CTDB), including the
  first and last tracks. A track that matches neither is repaired from CTDB's recovery
  data when possible, and the result is checked against both databases again before it
  is kept.
- Careful reading with libcdio-paranoia, drive offset lookup and per-drive settings,
  and an optional warm-up read for drives that pause at the start of a disc.
- Rip logs (kept in the cache, 30 days for a clean rip, a year for one with trouble),
  and an optional cue sheet and short log in each album folder.
- Library > Indexes and attributes: Tracker columns for the new attributes, search
  indexes that can be added or removed again, saved queries for how files were ripped,
  and Tracker layouts for album folders.
- A Deskbar item and a desktop replicant that show the disc and how a rip is going.
- Rip when inserted, with a pause to look over matches first; an Eject button; your
  own file name patterns; retry for failed encodes.
- Scriptable with `hey`, and the user guide is inside the app (App > User Guide).

### Known limitations

- Verification only works for discs AccurateRip and CTDB know. Both leave out a little
  audio at the very start of the first track and the very end of the last, so a match
  vouches for everything else. CTDB repair needs every track ripped in one go and
  doesn't handle a rip made with the wrong drive offset.
- Careful reading can't catch a drive that returns the same wrong audio every time.
  It's much slower than ordinary reading.
- Tested mostly on one internal drive, an HL-DT-ST DVDRAM GUD0N, and one laptop drive.
  A USB drive I tried never mounted an audio CD in Haiku.
- Not yet tried with real discs: compilations, discs that also carry computer data, and
  discs with CD-Text.
- 64-bit x86 only. It has been tested on development builds newer than R1 beta 6, not
  yet on the beta 6 release itself.
