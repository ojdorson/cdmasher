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
  inside. If one isn't set, you're asked when you rip.
- **Drive:** the drive offset corrects where your drive starts reading. "Drive
  Calibration" fetches AccurateRip's public drive list and lets you check the
  offset or type your own. It doesn't repair read errors. You can also choose how
  that drive reads: directly, and with a warm-up read first.
- **Lookup:** which source to show first, and gnudb. gnudb asks for your email
  address with every lookup; it's sent only to gnudb, and only while gnudb is on.
- **Library:** search indexes, the attributes Tracker can show as columns, and a
  Tracker layout for new album folders.
- **Tools:** the programs used for encoding and downloads.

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
   ripping" in Preferences, on the Drive tab.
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
reads through cdparanoia, confirms where each track starts and ends, then reads
the track again and compares. It takes much longer. A track it can't confirm is
saved, marked Uncertain, and the disc isn't ejected.

If ordinary reading has trouble (a failure, retries or long pauses), CD Masher
offers to rip those tracks, or the whole rip, again with Careful reading. That
replaces their files. If you stopped the rip, it offers just the problem tracks.

## Rip logs

Each album folder gets a dated log listing its files, how each track was read, a
CRC-32 of the audio, and any problems.

## Finding your music

CD Masher saves details as file attributes. With the indexes added (Library menu,
"Indexes and attributes"), Haiku's Find and queries can search them. Files that
were there before an index was added need re-indexing.

For columns in Tracker, arrange one album folder the way you like, close it, and
copy its layout in Preferences. Only folders that hold audio files get a layout.

## Disc menu

- Look up again
- Read directly from the drive: on by default. Off, tracks are copied through
  Haiku's CD file system, and the drive offset isn't applied.
- Drive Calibration

## Feedback

Feature requests and bug reports: development@thedorsons.com. Please include
the CD Masher version from the About window, your drive's name, and the rip log.
