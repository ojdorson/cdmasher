# CD Masher user guide

## Install

CD Masher runs on 64-bit Haiku. Download the .hpkg, then in Terminal:

    pkgman install /path/to/cdmasher-<version>-x86_64.hpkg

pkgman also installs the programs CD Masher needs. It then appears in the
Deskbar under Applications. To remove it, run `pkgman uninstall cdmasher`.

## First launch

Preferences opens by itself the first time. It's also in the App menu. Changes
take effect right away.

- **Folders:** where each format's files go. Each album gets its own folders
  inside. If one isn't set, you're asked when you rip. You can also have a cue
  sheet and a short rip log saved in each album folder.
- **Drive Calibration:** the drive offset corrects where your drive starts reading. "Look up &
  apply" fetches AccurateRip's public drive list and applies your drive's entry, or you
  can type your own. It doesn't repair read errors, and the few samples that fall
  outside the disc's audio are saved as silence. This tab is also where you choose
  how the drive reads: with a warm-up read first, and carefully (each part reread and
  compared).

## Ripping

1. Insert an audio CD. CD Masher looks it up.
2. Use the arrows beside the disc details to step through matches, and the Source
   menu to switch between MusicBrainz, gnudb, CD-Text and Haiku's own details.
   The cover has its own arrows. Click it to see it full size. To use your own,
   drag an image file from Tracker onto the cover.
3. Edit anything that's wrong. The check column picks which tracks to rip.
   Looked-up names get ordinary keyboard punctuation, such as straight quotes,
   so you can type them when searching. Accented letters are kept.
4. Choose a lossless format, a lossy format, or both. Check each box you want.
5. If your drive pauses at the start of a disc, turn on "Warm up the drive before
   ripping" in Preferences, on the Drive Calibration tab.
6. Click Rip. If files already exist, you can replace them or skip them. A disc
   beside the format menus fills as it's read. When the rip succeeds, a small
   window there lists the saved files; click it to open their folder.

The Eject button, at the bottom left, ejects the disc. So does Disc > Eject
disc.

CD Masher asks the drive to start the disc when it first sees it, and again as a
rip begins. On the drive it was tested with, that avoids a short stall early in a
cold read. An idle drive stops the disc by itself.

## Rip when inserted

Check "Rip when inserted" to work through a stack of discs. When you insert one,
CD Masher looks it up, and once your preferred source has answered, waits 10
seconds, then rips it with your current settings. Click or press a key in the window to pause and look around, then click
Rip when you're ready. It won't start by itself if there's no match, or for a disc
that was already in the drive when you opened CD Masher. It still stops for
questions, such as a missing folder or files that already exist. With "Eject disc
when done" also checked, just feed it the next disc.

The year is the album's first release. The date of your pressing is kept
separately.

## Careful reading

Check "Careful reading" for discs you care most about, or ones that are worn. It
reads through paranoia, confirms where each track starts and ends, then reads
the track again and compares. It takes much longer. A track it can't confirm is
saved, marked Uncertain, and the disc isn't ejected.

If ordinary reading has trouble (a failure, retries or long pauses), CD Masher
offers to rip those tracks, or the whole rip, again with Careful reading. That
replaces their files. If you stopped the rip, it offers just the problem tracks.

## Rip logs and cue sheets

Every rip is logged in full in CD Masher's cache folder: how each track was read, a
CRC-32 of the audio, any pauses or retries, and how long reading waited for the
encoders. Disc > Show Rip Logs opens the folder. Logs of clean rips are cleared after
30 days; logs that mention trouble are kept for a year.

Preferences > Folders can also save a cue sheet, and a short rip log with each
track's checksum, in every album folder. A cue sheet can't number a hidden track
before track 1, so it only mentions it.

## How each file was ripped

Besides the tags, each file gets attributes that begin with `Rip:` and say how it
was ripped, such as whether a second read agreed. Library > Indexes and attributes
adds them to Haiku, so Tracker can show them as columns and Find can search them,
and adds indexes for them, checked by default. The Library > Queries menu searches
them: uncertain rips, how tracks were read, when they were ripped, and which drive
read them. A query only finds files on drives that have the indexes, ripped by a
version that writes the attributes.

## Updating tags from attributes

Changes you make to a file's attributes in Tracker, such as a title or a genre, don't
reach the tags inside the file. Library > Update tags from attributes copies them in,
for MP3, Apple Lossless, AAC, FLAC, Ogg Vorbis and Opus files in all your music folders
and the folders in them, or in one folder you choose instead. Check shows how many files would change; Update tags changes
them. Only tags that differ from an attribute are touched, nothing is removed, and
covers and other tags stay as they are. It changes the files themselves, so keep a copy
of anything you'd hate to lose.

A short while after CD Masher starts, it also checks the folders your music is saved
in for files whose attributes you edited since the last check, and tells you if their
tags differ. It only looks at file information, never opens audio files for this,
and stops if you start a rip. Preferences > Library can make it update the tags by
itself, or turn the check off.

## Finding your music

CD Masher saves details as file attributes. With the indexes added (Library menu,
"Indexes and attributes"), Haiku's Find and queries can search them. Files that
were there before an index was added need re-indexing.

For columns in Tracker, arrange one album folder the way you like, close it, and
copy its layout in Preferences. Only folders that hold audio files get a layout.

## Disc menu

- Look up again

## Feedback

Feature requests and bug reports: development@thedorsons.com. Please include
the CD Masher version from the About window, your drive's name, and the rip log.
