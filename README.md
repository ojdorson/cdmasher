# CD Masher

A CD ripper and encoder for Haiku. Early development.

- Looks discs up on MusicBrainz, with cover art from the Cover Art Archive
- Encodes FLAC, Apple Lossless and one lossy format (MP3, AAC, Ogg Vorbis or Opus)
  from a single read, each format with its own folder setting
- Saves a rip log in each album folder, with a CRC-32 of every track read
- Writes tags and file attributes, and checks every file after encoding
- Adds the music indexes a drive is missing and re-indexes existing files

Rips are read straight from the drive by default. Careful reading adds error
checking; rips aren't compared with AccurateRip or any other database.

## Requirements

    pkgman install lame flac_tools ffmpeg8_tools curl taglib2

Building also needs `taglib2_devel`.

The setup window, shown on first launch and in the App menu, checks for these.

## Building

    make

## Careful reading

Uses the paranoia library from cdparanoia III 10.2 by Monty and Xiph.Org, in
`cdparanoia/`, unmodified and under the LGPL 2.1 (`cdparanoia/COPYING-LGPL`).
`ParanoiaDrive.cpp` takes the place of its drive interface. Its tests are in
`tools/paranoia-test/`.
