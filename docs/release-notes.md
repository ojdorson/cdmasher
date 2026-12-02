# Release notes

## 0.9.0 beta 1

The first beta. Expect rough edges, and keep copies of anything you'd hate to
lose.

### Features

- Disc details from MusicBrainz, gnudb and CD-Text, with covers from the Cover
  Art Archive
- One lossless format (FLAC or Apple Lossless) and one lossy format (MP3, AAC,
  Ogg Vorbis or Opus) from a single read
- Tags, covers and Haiku file attributes, with each file checked after encoding
- Careful reading with libcdio-paranoia, rip logs and drive offset correction
- Search index and attribute setup, and Tracker layouts for album folders
- Rip when inserted, with a pause to look over matches first
- An offer to redo troubled tracks with Careful reading
- An Eject button
- An animated disc that shows how a rip is going, then lists the saved files; click
  the list to open their folder
- Looked-up names use ordinary keyboard punctuation
- Drive settings, per drive, on the Drive Calibration tab of
  Preferences: the offset, which it looks up, a warm-up read for drives that pause at
  the start of a disc, and careful reading. Tracks are always read directly from the
  drive
- The full log of every rip is kept in the cache (Disc > Show Rip Logs): 30 days for
  a clean rip, a year for one with trouble. It says where and when reading paused,
  how long it waited for an encoder, and whether the warm-up was on.
- Optional cue sheet and short rip log in each album folder
- Files carry `Rip:` attributes that say how they were ripped. Library > Indexes and
  attributes adds them to Haiku. Library > Queries opens saved Tracker queries for
  them: uncertain rips, how tracks were read, when they were ripped, and which drive
  read them.
- Library > Update tags from attributes copies changes made to the attributes into
  the tags inside MP3, Apple Lossless, AAC, FLAC, Ogg Vorbis and Opus files in all
  your music folders. A quiet
  check at launch notices attributes edited since the last one, and offers
  to do it (Preferences > Library). Files less than ten minutes old are left alone,
  and the check can run during a rip
- Hidden tracks before track 1 and multiple-disc sets have worked with real discs

### Known limitations

- Rips aren't verified against AccurateRip (accuraterip.com) or any other
  database. I know this matters and I'm working on it.
- Careful reading can't catch a drive that returns the same wrong audio every
  time. Its correction of real disc damage hasn't been proven yet. It's much
  slower than ordinary reading.
- Tested mostly on one internal drive, an HL-DT-ST DVDRAM GUD0N. A USB drive I
  tried never mounted an audio CD in Haiku.
- Not yet tried with real discs: compilations, discs that also carry computer
  data, and discs with CD-Text.
- 64-bit x86 only. It has been tested on development builds newer than R1 beta 6,
  not yet on the beta 6 release itself.
- English only.
- Covers come only from MusicBrainz releases.
- MediaPlayer shows a black video area for files with an embedded cover.
- No custom file naming yet.
