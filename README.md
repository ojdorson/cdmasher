# CD Masher

A CD ripper for Haiku built to produce the best copy of your disc, and to prove it. It reads securely (error-checked reads, with your drive's offset looked up or measured), checks every track against AccurateRip and the CUETools Database, and when a track won't verify it keeps working at it: another read, another drive, the readings of every drive combined, or a repair from the CUETools recovery data. Each track ends with a plain verdict on how good it is. For 64-bit x86.

![CD Masher's main window](docs/screenshots/main-window.png)

**Got more than one optical drive?** CD Masher rips from all of them at once: a tab per drive, a monitor that shows every drive at a glance, one notification per finished disc, and help when Haiku fails to mount a disc. It has ripped seven discs in seven drives at the same moment. See [Several drives at once](docs/user-guide.md#several-drives-at-once).

**New in 1.0:** CD Masher remembers each disc, so your matches, edits and covers come back when it goes in again; search by name or paste a MusicBrainz or Discogs release ID; discs Haiku fails to mount are nudged until they do, so a stack of discs in several drives all get ripped; accurate live read speeds; and settings and records that survive a crash or a power cut. See the [release notes](docs/release-notes.md) for 1.0 and the betas before it.

## Install

Download the .hpkg from the
[releases page](https://github.com/ojdorson/cdmasher/releases), then in Terminal:

    pkgman install /path/to/the-downloaded.hpkg

pkgman installs everything CD Masher needs along with it: LAME, the FLAC and
FFmpeg tools, curl and TagLib. There's nothing to set up first.

## Features

See the [user guide](docs/user-guide.md) and the
[release notes](docs/release-notes.md), which list what's still missing.

**Ripping**
- Reads straight from the drive, one tab per drive, any number of drives at once, with a Rip monitor, desktop widgets and a Deskbar item that show every drive's progress, speed and state
- Careful reading adds error checking: each track is read twice and compared
- Encodes FLAC, Apple Lossless and one lossy format (MP3, AAC, Ogg Vorbis or Opus)
  from a single read, each format with its own folder setting; uncompressed WAV copies
  too, with tags, the cover and a stored checksum of the audio
- Rip when inserted works through a stack of discs

**Knowing the rip is good**
- Checks every track against AccurateRip and the CUETools Database (CTDB), and can
  repair damaged tracks from CTDB's recovery data
- A track that won't verify is read again carefully, tried in another drive, and recovered
  by combining the readings of every drive. The strip on each tab says where a disc
  stands and offers what can still help, down to "this is the best we could do", with how audible the doubtful spots are likely to be
- Knows when a database can't judge a disc (an entry for another pressing) and says
  "Read cleanly" and "Read without errors" instead of crying wolf
- A disc already in your library says so, by format, and can rip only what's missing

**Details and tags**
- Looks discs up on MusicBrainz and reads CD-Text. Discogs (with a free token of your own) adds genre, label and catalog numbers, and gnudb can be turned
  on with your own email address, which it requires and which is sent only to it
- Remembers the release, edits and cover you chose for each disc, and applies them the next time it goes in, even offline
- Search by name, or by pasting a MusicBrainz or Discogs release ID or address, for a single, a promo, or a disc nothing matched
- Covers from the Cover Art Archive, iTunes, Deezer, Discogs or a picture already in
  the album folder, each size-limited per format
- Writes tags, ReplayGain and Haiku file attributes, and checks every file after encoding
- Records how each file was ripped in `Rip:` attributes, which Tracker and Find can use,
  and adds the music indexes a drive is missing

**Housekeeping**
- A full log of every rip, optional cue sheets and the whole disc as one FLAC
- One notification per finished rip, naming the drive and what verified, and a click on the folder
  drawing opens the album
- Keeps only what can't be fetched again, and cleans the rest up when it starts

The Haiku file attributes it writes, and how it handles the `Audio:` / `Media:` twins, are
documented in the shared [attribute reference](https://github.com/ojdorson/haiku-music-attributes).

## Screenshots

Seven drives ripping at once, one tab each:

![Seven drives ripping at once](docs/screenshots/rip-progress.png)

The Rip monitor shows every drive at a glance:

![The Rip monitor](docs/screenshots/rip-monitor-column.png)

The Drives menu lists every drive and opens and closes all the trays:

![The Drives menu](docs/screenshots/drives-menu.png)

Each format has its own folder:

![Folder preferences](docs/screenshots/preferences-library.png)

Choosing where disc details come from:

![Lookup preferences](docs/screenshots/preferences-lookup.png)

Settings for each drive, including how it reads:

![Drive preferences](docs/screenshots/preferences-drive.png)

## Building

This is only needed to build from source. Installing the .hpkg doesn't need it.

    pkgman install lame flac_tools ffmpeg8_tools curl taglib2 taglib2_devel libcdio_devel \
        libcdio_paranoia_devel
    make

To make a package, run `packaging/make-package.sh` on Haiku. The user guide page,
`docs/index.html`, is made from `docs/user-guide.md` with
[haiku-userguide](https://github.com/ojdorson/haiku-userguide)'s `md2html.py` whenever the
guide changes.

### Discogs

Discogs only answers requests that carry a token. Each user generates their own (free)
at discogs.com > Settings > Developers and pastes it into Preferences > Lookup, which
has a button that opens the page. If you want a build with an application key of your
own baked in, copy `DiscogsKey.h.example` to `DiscogsKey.h` (git ignores it) and fill
it in; the token field is then hidden.

## Careful reading

Uses libcdio-paranoia (the `libcdio_paranoia` package), a maintained fork of
Monty and Xiph.Org's cdparanoia. Haiku has no libcdio driver for audio drives, so
`ParanoiaDrive.cpp` points the library at CD Masher's own reads. Its tests are in
`tools/paranoia-test/`. To build, install `libcdio_paranoia_devel`.

## License and credit

CD Masher's source is released under the MIT License (see `LICENSE`). It links
libcdio and libcdio-paranoia, which are under the GNU GPL v3, so the built
program and its package are distributed under the GPL v3 as well.

If you build on CD Masher, I'd appreciate a credit line in your About window with
a link to <https://github.com/ojdorson/cdmasher>. This is a request, not a
condition of the license.

