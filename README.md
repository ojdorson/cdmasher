# CD Masher

A CD ripper and encoder for Haiku. In beta, for 64-bit x86.

![CD Masher's main window](docs/screenshots/main-window.png)

## Install

Download the .hpkg from the
[releases page](https://github.com/ojdorson/cdmasher/releases), then in Terminal:

    pkgman install /path/to/the-downloaded.hpkg

pkgman installs everything CD Masher needs along with it: LAME, the FLAC and
FFmpeg tools, curl and TagLib. There's nothing to set up first.

## Features

See the [user guide](docs/user-guide.md) and the
[release notes](docs/release-notes.md), which list what's still missing.

- Looks discs up on MusicBrainz and reads CD-Text. Discogs (with a free token of your own) adds genre, label and catalog numbers, and gnudb can be turned
  on with your own email address, which it requires and which is sent only to it.
- Covers from the Cover Art Archive, iTunes, Deezer, Discogs or a picture already in
  the album folder, each size-limited per format
- Encodes FLAC, Apple Lossless and one lossy format (MP3, AAC, Ogg Vorbis or Opus)
  from a single read, each format with its own folder setting
- Keeps a full log of every rip in the cache, and can save a cue sheet and a short
  rip log in each album folder
- Records how each file was ripped in `Rip:` attributes, which Tracker and Find can use
- Writes tags and file attributes, and checks every file after encoding
- Adds the music indexes a drive is missing and re-indexes existing files
- Checks every track against AccurateRip and the CUETools Database (CTDB), and can
  repair damaged tracks from CTDB's recovery data
- Rips from several drives at once, each in its own tab, with a Rip monitor window
  and desktop widget that show every drive's progress, speed and state
- Recovers a damaged track by combining several drives' reads, and writes ReplayGain
  tags
- A Deskbar item shows the disc, the rip's progress and its outcome, and clicks through
  to the app

Rips are read straight from the drive. Careful reading adds error checking, and the
AccurateRip and CTDB checks say whether a track is known to be accurate.

The Haiku file attributes it writes, and how it handles the `Audio:` / `Media:` twins, are
documented in the shared [attribute reference](https://github.com/ojdorson/haiku-music-attributes).

## Screenshots

Several drives ripping at once, in the Rip monitor:

![The Rip monitor](docs/screenshots/rip-monitor-column.png)

Each format has its own folder:

![Folder preferences](docs/screenshots/preferences-library.png)

Choosing where disc details come from:

![Lookup preferences](docs/screenshots/preferences-lookup.png)

Settings for each drive, including how it reads:

![Drive preferences](docs/screenshots/preferences-drive.png)

## Building

This is only needed to build from source. Installing the .hpkg doesn't need it.

    pkgman install lame flac_tools ffmpeg8_tools curl taglib2 taglib2_devel
    make

To make a package, run `packaging/make-package.sh` on Haiku.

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

