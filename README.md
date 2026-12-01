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

- Looks discs up on MusicBrainz, with cover art from the Cover Art Archive, and
  reads CD-Text. gnudb can be turned on with your own email address, which it
  requires and which is sent only to it.
- Encodes FLAC, Apple Lossless and one lossy format (MP3, AAC, Ogg Vorbis or Opus)
  from a single read, each format with its own folder setting
- Saves a rip log in each album folder, with a CRC-32 of every track read
- Writes tags and file attributes, and checks every file after encoding
- Adds the music indexes a drive is missing and re-indexes existing files

Rips are read straight from the drive by default. Careful reading adds error
checking; rips aren't compared with AccurateRip or any other database.

## Screenshots

Each format has its own folder:

![Folder preferences](docs/screenshots/preferences-folders.png)

Choosing where disc details come from:

![Lookup preferences](docs/screenshots/preferences-lookup.png)

Settings for each drive, including how it reads:

![Drive preferences](docs/screenshots/preferences-drive.png)

## Building

This is only needed to build from source. Installing the .hpkg doesn't need it.

    pkgman install lame flac_tools ffmpeg8_tools curl taglib2 taglib2_devel
    make

To make a package, run `packaging/make-package.sh` on Haiku.

## Careful reading

Uses the paranoia library from cdparanoia III 10.2 by Monty and Xiph.Org, in
`cdparanoia/`, unmodified and under the LGPL 2.1 (`cdparanoia/COPYING-LGPL`).
`ParanoiaDrive.cpp` takes the place of its drive interface. Its tests are in
`tools/paranoia-test/`.

## License and credit

CD Masher is released under the MIT License (see `LICENSE`). The cdparanoia
library in `cdparanoia/` keeps its own license, the LGPL 2.1.

If you build on CD Masher, I'd appreciate a credit line in your About window with
a link to <https://github.com/ojdorson/cdmasher>. This is a request, not a
condition of the license.

