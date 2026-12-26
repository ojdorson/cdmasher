# Release notes

## 1.0.1

- **WAV copies.** A new **WAV** box next to the format row saves each track as an uncompressed WAV file in its own folder (set in Preferences > Library). The tags and the cover go in the file, the tags also become Haiku attributes, and a checksum of the audio is kept in the **Rip:AudioHash** attribute, because a WAV file has none of its own. The audio is checked against what was read, like every other format.
- **One genre list for the whole suite.** The cleaned-up genre list can now be switched off (Preferences > Genres); the choice is shared with Pantry and is off until you turn it on. When it is off, genres are saved as the source gives them. When it is on, the source's own wording shows in a tooltip. The list has more genres and sub-genres.
- **Shared folders and Discogs token.** CD Masher uses the library folders and the Discogs token the other apps already know, and tells them about yours.
- **Setup assistant.** Each step now says why it matters, in plain words, and there is a one-folder shortcut that points every format at the same folder.
- **The user guide opens from the shared guide window** that Pantry uses as well.

## 1.0

CD Masher 1.0 is the first full release. It rips the discs you have with every drive you have, checks every track against two databases, and when a track won't verify it keeps working at it until you have the best rip your drives can make. Then it remembers what you decided about each disc, so the next time is easier.

### Why you'll want it

- **Rip a whole stack of discs at once.** One tab per drive, every drive reading at the same time. It was tested with seven drives, all ripping together, with no failed tracks.
- **Every track is checked.** AccurateRip and the CUETools Database vouch for each track, and a damaged one is repaired from CTDB's recovery data when possible.
- **A track that won't verify gets worked on.** A plain read, then an automatic careful read, then another drive, then Recover, which combines the readings of every drive. It stops with an honest "this is the best we could do" and tells you how audible the doubtful spots are likely to be.
- **It never makes you rip the same disc twice by mistake.** A disc already in your library says so, by format, and can rip only what is missing.
- **It remembers every disc.** The match you picked, your own edits and your cover choice come back the moment the disc goes in, even offline.
- **FLAC, Apple Lossless and a lossy format from one read.** MP3, AAC, Ogg Vorbis or Opus, each with its own folder, with tags, covers, ReplayGain and Haiku file attributes written for you.
- **Built for Haiku.** Native, scriptable with `hey`, with a Rip monitor, desktop widgets, a Deskbar item and a user guide inside the app.

### New since beta 3

**Remembers each disc**
- **Your choices come back.** When you rip a disc, CD Masher saves the release you picked (or your own edits to it) and the cover you chose. The next time the disc goes in, they are applied at once, without waiting for the lookups.
- **The Source menu says so**: **Your edits (from previous rip)** appears as its own source. A match you picked without editing shows its plain source.
- **New matches are pointed out, never switched to.** If a lookup now offers releases that weren't there when you saved, the match arrows say "N new matches since you saved this", and the new ones are marked.
- **Disc > Forget saved details for this disc** starts over, and **Look up Album again** (Alt+R) looks again without them for once.

**Finding the right release**
- **Search by name or ID.** **Source > Search by name…** now opens a window where you can type an artist and album, or paste a MusicBrainz or Discogs release ID or web address, and choose the release the disc belongs to. Discogs is searched too once your token is set (Preferences > Lookup).

**Mounting a disc is dependable**
- **Haiku sometimes never notices a disc.** With several drives, Haiku's disk system can miss a disc's arrival, and the disc then sits in its drive unmounted. CD Masher now notices, retries, and when that isn't enough moves the tray out and back in (up to three times, resting longer each time) until Haiku sees it. It only does this for audio discs, only in a drive that can close its own tray, and never in a drive that is in use. The Mount and Load buttons do the same.
- **Seven discs inserted at once all mounted**, on a machine where Haiku had mounted three of them.
- **Open and close trays from the Drives menu.** One drive: **Open tray** and **Close tray**. Several: **Open all trays** and **Close all trays**.

**Made for one drive or many**
- **The Drives menu fits your machine.** It is **Drive** with one drive and **Drives** with several, and every wording follows: one drive, two drives; one track, two tracks; "1 file already exists".
- **The Rip monitor** shows its "All drives" totals only when there is more than one drive.
- **Drive preferences…** in the Drives menu opens the drive you are looking at.

**Honest and accurate**
- **No more stale banners.** A disc whose saved notes no longer have files behind them says so, with a button to rip the whole disc. Nothing says "verified" for files that aren't there.
- **Live read speed is accurate** while a careful read is running. Before, it jumped between 0× and 5×.
- **"Skip them" with every file already there** now says "Nothing to rip: every file already exists" instead of running an empty rip. A partial skip still rips only the missing files.
- **Ripping a whole disc again** asks once about earlier tries and your library, and doesn't ask again once you've answered.
- **The rip animation keeps moving** while a track is read again.
- **Quitting during a rip** asks, and the safe answer, **Keep ripping**, is the default. **Look up Album again** and **Open tray** are greyed while a rip runs.

**Safe against crashes and power cuts**
- **Settings, records and saved discs are flushed to disk** before they replace the old file, and the last good copy is kept as a fallback.
- **A finished file is synced to the disk**, and an empty or far-too-short file left by a power cut counts as missing, not done.
- **Disc reads use a protected memory area** that avoids two kernel panics seen with several drives reading at once.
- **About says 1.0.** It said "1.0-beta" before.

### Everything that came earlier

1.0 includes everything from the betas below: the setup assistant, the update check, the strip on each tab, the library check, careful reading and Recover, simultaneous rips, search by name, CTDB repair, and more.

### Known limitations

- Verification only works for discs AccurateRip and CTDB know. Both leave out a little audio at the very start of the first track and the very end of the last, so a match vouches for everything else. CTDB repair needs every track ripped in one go and doesn't handle a rip made with the wrong drive offset.
- Careful reading can't catch a drive that returns the same wrong audio every time. It is much slower than ordinary reading.
- Haiku's AHCI driver allows one command at a time on a controller, so rips that share a controller with your output disk take turns.
- 64-bit x86 only.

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
