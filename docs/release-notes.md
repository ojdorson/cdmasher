# Release notes

## 1.0 beta 3

The biggest release so far. CD Masher now rips with all your drives at once, tells you what it knows about every disc, and does the escalating for you when a track won't verify.

### One strip per disc

- **A strip under the tabs says what to do next.** Already in your library and verified; in your library but missing a format or some tracks; a disc that didn't verify last time and this drive hasn't tried; a drive that has done what it can; the best we could do. Each offers only what can still help. A new disc gets none.
- **Library check.** A disc already ripped says so, by format, with what verified. It can rip just the missing tracks, or only the format that isn't there.
- **A banner explains each automatic step** while it runs, and a notification at the end says which drive finished, how many tracks verified and what's left.

### When a track won't verify

- **Careful reading starts by itself** when a drive had trouble with a track that nothing vouches for.
- **Try in this drive.** Put the disc in a drive that hasn't read it: a plain read first, then, if a database can judge the disc, Recover with the readings other drives saved. The strip offers the drives that haven't tried; **Stop and try another drive…** does the same from a drive that is struggling, and ejects the stalled disc.
- **A drive that has done what it can says so**, and offers another drive, or Recover when it is your only one. **Rip only those tracks** handles a replacement or polished disc.
- **Honest about what a database can say.** A disc whose only entry is another pressing doesn't make its other tracks suspect. New statuses: **Read cleanly**, **Read with trouble**, **Read without errors** (a careful read agreed), **Not in database**, and for tracks waiting their turn **Waiting: read**, **Waiting: careful read**, **Waiting: Recover**, **Waiting: encode**.
- **Check by careful reading** for a disc no database knows. **Best we could do** says how audible the doubtful spots are likely to be.
- **Verdict words:** Verified, Mismatch, Suspect, Not in database, Not checked (beta 2 wrote "No match" and "No results"; the saved queries find both).

### Several drives

- **One tab per drive**, with Alt+1 to Alt+9, a **Drives** menu, simultaneous rips and calibration on several drives at once.
- **Rip monitor, desktop widgets and a Deskbar item** show every drive's progress, speed and state.
- **After every rip** that wasn't stopped, a drawing of the album's folder lists the saved files; click it to open the folder. The dialog's OK takes you to that drive's tab.
- **Recover this track** combines repeated reads from every drive, with CTDB parity repair for damage. **Drives agree** marks a track verified when three or more drives of different makes read it alike and no database knows it.
- **Compact records** of tracks that didn't verify, a banner when the disc returns, a weekly re-check from the saved checksums, and a list under Library.

### Finding the right release

- **Search by name** (Source menu) finds a release for a disc nothing matched, or a single or promo. For short discs each row shows its release's own artist and track length, and only releases that fit the disc are listed, with a box for the rest.
- **Covers** are offered square first, then largest. Discogs sets are split by disc.

### Safer and tidier

- **Settings and records are written whole** and moved into place, so a crash can't cost you them. Attributes are created one thread at a time.
- **Working files** live in one hidden folder at the top of the music drive. A cleanup at launch keeps the cache small, with a retention for each kind of file (see the user guide).
- **Tags and attributes** survive redoing a track: the old file's tags, cover and attributes are carried over.
- Many fixes: tabs that kept a disc that was gone, banners that stuck or contradicted each other, a clean read being called doubtful because another pressing disagreed, a crash on the Left arrow in the track list after a reload, and more.

### Also

- **ReplayGain** tags in every format. **Glitch grading** of doubtful sectors. **Another release's copy** replaces a track that never verified. A drive that isn't in AccurateRip's list can find its own offset from a disc.
- **CD-Text** is read on request, and sources are listed best first.

## 1.0 beta 2

Since beta 1:

- **Setup assistant.** It opens on first launch, and is under App > Setup assistant. It
  lists what needs setting up, says what's recommended, and either applies it or opens the
  place to choose for yourself: tools, folders, attributes, indexes, verification, drive
  offset and lookup sources. Apply all recommended also looks up your drive's offset.
- **Update check.** About once a day CD Masher asks GitHub for a newer release and shows a
  notification with a link to the download page. App > Check for updates asks right away,
  and Preferences > Lookup turns it off. Updates are never installed for you.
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
