# CD Masher user guide

CD Masher rips audio CDs into tagged music files, with covers, Haiku file attributes
and a record of how each file was read.

![CD Masher's main window](screenshots/main-window.png)

## Quick start

1. Insert an audio CD. CD Masher looks it up.
2. Check the album details and cover.
3. Check **Save lossless files**, **Save lossy files** or both, and choose a format for each.
4. Click **Rip**. If a format has no folder yet, you're asked for one.

> The setup assistant opens by itself the first time you run CD Masher, and is always under **App > Setup assistant**. It lists what needs setting up (tools, folders, attributes, indexes, verification, your drive's offset and where disc details come from), says what is recommended, and either applies it for you or opens the place where you can choose for yourself. Preferences changes take effect right away.

## Disc details

CD Masher shows the likeliest release first. When there are several, the arrows beside
the details step through them, and the **Source** menu switches between them:

- **MusicBrainz:** releases, covers, composers and original years.
- **gnudb:** a large community database of titles. It's off until you turn it on in Preferences and enter your own email address, which gnudb requires. Your address is sent only to gnudb.
- **CD-Text:** titles stored on some discs. Works offline.
- **Haiku:** the names Haiku itself shows for the disc.
- **Discogs:** genre, label, catalog numbers and track titles, found by the disc's barcode or by the album's names. It needs a free token from your own Discogs account: in **Preferences > Lookup** choose **Get a token on Discogs**, sign in, choose **Generate new token**, and paste it into the token field. The token stays on your computer. Without one, Discogs is simply skipped. Discogs censors some titles, so MusicBrainz is usually better for names.

**Preferences > Lookup** has a checkbox for each source. A source that is turned off isn't asked and isn't in the Source menu.

![Choosing where disc details come from](screenshots/preferences-lookup.png)

Every field can be edited. The check column picks which tracks to rip, and the fields
under the list edit the selected track. Right-click the column titles to show or hide
**Composer** and **ISRC**. Check **Compilation** for an album by various artists.

**Year** is the album's first release. **This release** is the date of your pressing,
and is kept separately.

Looked-up names get ordinary keyboard punctuation, such as straight quotes, so you can
type them when searching. Accented letters and other scripts are kept. CD Masher
remembers the release you chose for a disc.

### Covers

![Artwork preferences](screenshots/preferences-artwork.png)

The arrows beside the cover step through the covers of all the matching releases. Click
the cover to see it full size, where you can zoom and pan. To use your own, drag an
image file from Tracker onto it.

Covers come from the Cover Art Archive (through MusicBrainz), iTunes, Deezer, Discogs and a picture already in the album folder. Turn each on in **Preferences > Artwork**; the cover viewer says where the picture shown came from.

Lossy and lossless files each have their own cover size: the original, 1200, 1000 or
600 pixels, or none. Choose them in **Preferences > Artwork**, where **Also save the
original cover in the album folder** keeps the full picture beside the music.

To change one track's title, artist or composer, double-click it. A small window stays
open beside the main one, with **Previous** and **Next** (or Alt+[ and Alt+]) to step
through the tracks. Click the check mark to include or skip a track.

## Formats

One lossless and one lossy format can be made from a single read of the disc.

![Ripping preferences](screenshots/preferences-ripping.png)

- **Lossless:** FLAC or Apple Lossless (ALAC). Nothing is lost, so there's no quality setting.
- **MP3:** V0 (the default, about 245 kbps), 320, V2 or V4.
- **AAC:** 256, 192 or 128 kbps.
- **Ogg Vorbis:** q8, q6 or q5, about 256 to 160 kbps.
- **Opus:** 192, 160, 128 or 96 kbps.

MP3 files get ID3v2.3 tags. You can add ID3v1 for very old players, but it cuts text at
30 characters (**Preferences > Ripping**).

![Folder preferences](screenshots/preferences-library.png)

Each format has its own folder, set in **Preferences > Library**. As standard, albums
are arranged like this:

    Album Artist/Album/01 - Title
    Album Artist/Album/1-01 - Title            (more than one disc)
    Album Artist/Album/01-01 - Title           (ten discs or more)
    Compilations/Album/01 - Artist - Title

### Your own file names

**Preferences > File names** has a pattern for albums and one for compilations, each
with an example under it. Type in a field, or click a tag to put it where the cursor
is. A slash starts a folder. The tags are:

- **The album:** `{album artist}`, `{album}`, `{year}` (first release), `{genre}`, `{disc}`
- **The track:** `{track}`, `{title}`, `{artist}`, `{composer}`, `{length}`, `{isrc}`
- **This release:** `{label}`, `{release date}`, `{release year}`, `{catalog}`, `{country}`, `{barcode}`

A tag with nothing to show is left out, along with brackets it leaves empty. To keep
pressings of an album apart, try `{album artist}/{album} ({release year}, {catalog})/{track} - {title}`.

A pattern needs at least one folder, and `{track}` in the file name. On multiple-disc
sets `{track}` reads like 1-01, unless the pattern has `{disc}`. In sets of ten discs
or more, disc numbers get two digits (01-01) so they sort in order. **Default** brings
back the standard patterns. Files already saved aren't renamed.

![File names preferences](screenshots/preferences-names.png)

If files already exist, you can replace them or skip them.

## Ripping

Click **Rip**. The disc beside the format menus fills as it's read. Each file is
encoded and then checked: it has to decode to the right length, and lossless files have
to match the audio that was read. When the rip succeeds, a small window lists the saved
files. Click it to open their folder.

- **Eject disc when done:** ejects after a rip with no failures.
- **Stop:** ends the rip. Unfinished files are removed.
- **Eject:** at the bottom left, or **Disc > Eject disc**.

Hidden audio before track 1 is offered as track 0, and isn't saved if it's only
silence.

## The Deskbar item and the desktop replicant

Haiku can put small live views, called replicants, in the Deskbar and on the desktop. CD Masher offers two, both in the **App** menu:

- **Show in Deskbar** adds a small disc to the tray. It's grey with no disc, silver with one, and its rim fills in blue as a rip goes, then turns green when it's done or orange if something needs a look.
- **Desktop replicant...** opens a window with a larger one that adds the album, artist and a progress bar. Drag the small handle at its lower right onto the desktop.

Click either to bring CD Masher forward (it's started if it isn't running). Right-click for **Rip**, **Eject**, and, on the desktop replicant, **Light text**, **Dark text** or **Panel background** (pick whichever reads best on your wallpaper), **Show or hide drag handle** and **Remove from desktop**. The Deskbar item has **Remove from Deskbar**.

![The Deskbar item](screenshots/deskbar-item.png)

![The desktop replicant](screenshots/replicant.png)

The replicants load their code from the installed CD Masher, so they need it installed (not just run from a build folder).

## Rip when inserted

Check **Rip when inserted** to work through a stack of discs. When you insert one, CD
Masher looks it up, waits 10 seconds once your preferred source has answered, then rips
it with your current settings. With **Eject disc when done** also checked, just feed it
the next disc.

> Click or press a key in the window to pause the countdown and look around. Click Rip when you're ready.

It won't start by itself if there's no match, or for a disc that was already in the
drive when you opened CD Masher. It still stops for questions, such as a missing folder
or files that already exist.

## Getting a good rip

### Drive offset

Each drive starts reading a little early or late. The offset corrects that. On the
**Drive** tab of Preferences, **Look up & apply** fetches AccurateRip's
public drive list and applies your drive's entry, or you can type your own.

![Drive](screenshots/preferences-drive.png)

An offset doesn't repair read errors, and it doesn't show that a rip was accurate. The
few samples that fall outside the disc's audio are saved as silence.

### Warm-up

Some drives pause if they've been idle. **Warm up the drive before ripping** gets those
pauses out of the way first. It's set for each drive.

### Careful reading

Use **Careful reading** for the discs you care most about, or worn ones. It reads
through paranoia, confirms where each track starts and ends, then reads the track again
and compares. It takes much longer. A track it can't confirm is saved, marked
**Uncertain**, and the disc isn't ejected. Listen to it before keeping it.

If ordinary reading has trouble, such as a failure, retries or long pauses, CD Masher
offers to rip those tracks, or the whole disc, again with Careful reading. That
replaces their files.

> Careful reading shows that separate reads agree. It can't catch a drive that returns the same wrong audio every time. That is what the databases are for: after each rip, CD Masher compares every track with AccurateRip and with the CUETools Database (CTDB), when they know the disc (both can be turned off in Preferences > Verification). A track that matches either is known to be accurate. Both databases leave out a little audio at the very start of the first track and the very end of the last (AccurateRip about 0.07 seconds, CTDB about 0.13), because drives disagree there, so a match vouches for everything else. Only the disc's table of contents is sent.

![Verification preferences](screenshots/preferences-verification.png)

### Repairing a damaged track

If a track matches neither AccurateRip nor CTDB, and CTDB knows the disc, CD Masher downloads its recovery data and tries to correct the track (damage up to about 40 sectors in a row). It only keeps a repair that then matches the database, and a repaired track is checked against AccurateRip again, so it can count as verified by both. It says so in the status, the rip log and the file's `Rip:Repaired` attribute. This needs the whole disc ripped in one go. Turn it off in **Preferences > Verification**.

### Several drives

Each optical drive has its own tab, labelled with its nickname and the album in it (set nicknames in **Preferences > Drive**). The **Drives** menu lists them all and opens **Drive preferences**. Drives rip at the same time, though drives on one controller card may share its speed.

You can choose which tracks to rip with the check boxes. Click a track's box to rip only it; Command or Control click adds or removes one; Shift click selects a range. A grey check means the track comes along because you chose something around it. Right-click a track for **Only this track**, **All except this track**, **Select all tracks**, **Recover this track** and **Use another release's copy**.

### A track that won't verify

When a track matches neither database, CD Masher says what happened rather than asking you to rip it again. A disc the databases don't know, read without trouble, is simply saved as a good copy. Otherwise:

- If your drive gave the other tracks AccurateRip matches and only this one fails, **Recover this track** reads it again and again, with every drive that has the disc, combining what they read until the audio matches a database. Put the disc in more drives and run it again to add their reads. When three or more drives of different makes read every sector alike, the track is marked **Drives agree**, which is evidence of its own.
- If it still doesn't match, the best copy is kept and its trouble spots are saved in a small record (Library > Tracks that didn't verify). A banner offers to try again when the disc comes back. Once a week CD Masher also looks the track up again from the saved sector checksums, without the disc, in case someone has since submitted a matching rip; this can be turned off in Preferences > Verification. Records older than a year, or beyond 200 MB, are offered for removal.
- The report says how likely the doubtful sectors are to be heard: a click or gap, a faint tick, or unlikely to be audible.
- **Disc > Test this disc's trouble spots on this drive** times one read of those sectors. Run it with the disc in each drive in turn and CD Masher ranks them, so you know which drive to recover with.
- **Use another release's copy** finds the same recording on another album you have ripped and verified (lossless first), and replaces the track with it after you confirm. The new file gets this album's tags and is marked Substituted. It may be a different master than the disc's own.

If no track of a disc matches a database, CD Masher notes it quietly: the disc is probably a pressing the database lacks. If most tracks match one pressing and a few don't, it rips those again silently when that pressing is well confirmed, and asks first when it isn't. A drive that isn't in AccurateRip's list can find its own offset: **Preferences > Drive > Detect from a disc**.

### ReplayGain

With additional informational tags on (Preferences > Artwork and tags), every file gets track ReplayGain tags and, when all of an album's tracks were ripped together, album tags too, in every format (Opus also gets the R128 tags players expect). The audio itself is never changed.

### The whole disc as one file

Tick **Save whole-disc image** under the format rows in the main window to also save the disc as a single FLAC file with a matching `.cue` sheet, the form archivists and audiophiles use. It keeps the audio exactly as pressed, including a hidden track before track 1, and the cue sheet marks where each track starts. Choose its folder in **Preferences > Library**. Every track is read for the image, whichever are ticked, and it is checked after encoding like the other files.

### If an encode fails

When reading worked but an encoder failed (a missing tool, a full disk), CD Masher keeps that track's audio for the rest of the session. The failure message offers **Retry failed encodes** (also in the **Disc** menu). Fix the problem, then retry: only the failed files are encoded, from the kept audio, without reading the disc again. The kept audio is deleted when you start another rip or quit.

## Rip logs and cue sheets

Every rip is logged in full in CD Masher's cache folder: how each track was read, a
CRC-32 of the audio, any pauses or retries, and how long reading waited for the
encoders. **Library > Show Rip Logs** opens the folder. Logs of clean rips are cleared
after 30 days, and logs that mention trouble are kept for a year.

Each log starts with the drive, the offset, and the disc's table of contents, then
lists every track (both reads' CRCs when Careful reading was on, and what AccurateRip and
CTDB said), and ends with a summary and a plain "No errors occurred" or a note that there
were doubts. The last line is a SHA-256 of everything above it, so a changed log can be
noticed: run `sha256sum` on the log without its last two lines and compare.

**Preferences > Ripping** can also save a cue sheet, and a short rip log with each
track's checksum, in every album folder. A cue sheet can't number a hidden track before
track 1, so it only mentions it.

## Your library

CD Masher saves details both as tags inside the files and as Haiku file attributes.
The names, types and the reasons behind them are listed in the
[attribute reference](https://github.com/ojdorson/haiku-music-attributes), shared with my other
music apps.

### Attributes and searching

**Library > Indexes and attributes** adds the music attributes to Haiku, so Tracker can
show them as columns, and adds indexes to your drives, so Find and queries can search
them. Music that was on a drive before an index was added needs re-indexing, which the
same window does.

![Indexes and attributes](screenshots/library.png)

### How each file was ripped

Attributes beginning with `Rip:` record how each file was read, such as whether a
second read agreed. The **Library > Queries** menu searches them:

- Uncertain rips
- Tracks read only once, or where a second read agreed
- Tracks AccurateRip verified, or that didn't match it
- Tracks read carefully, directly from the drive, or without offset correction
- Rips from the last 7 or 30 days
- Which drive read them

A query only finds files on drives that have the indexes.

### Updating tags from attributes

Changes you make to attributes in Tracker don't reach the tags inside the files.
That's the job of **Pantry**, CD Masher's companion for managing the library
(**Library > Open Pantry**, or github.com/ojdorson/pantry).

### Tracker columns

Arrange one album folder the way you like, close it, and copy its layout in
**Preferences > Library**. New album folders get it, and **Library > Apply music column
layout** gives it to existing ones. Only folders that hold audio files are changed.

## Scripting (for developers)

CD Masher can be driven with `hey`, which is handy for testing without clicking. Address the main window:

    A=application/x-vnd.OJDorson-CDMasher
    hey $A GET State of Window 0          # starting, ready, ripping, done
    hey $A GET Tracks of Window 0         # one line per track: checked state, title, status
    hey $A GET Last of Window 0           # summary of the last rip: saved, failed, skipped, AccurateRip
    hey $A SET Selection to "1-3,5" of Window 0   # also: all, none, 6
    hey $A DO Rip of Window 0             # rip the checked tracks (never prompts)
    hey $A DO Stop of Window 0
    hey $A DO Eject of Window 0
    hey $A DO Retry of Window 0           # retry failed encodes from the kept audio

Other readable and settable properties include PreferredSource (musicbrainz, gnudb, cdtext, haiku or discogs), DiscogsToken (reading says only whether one is set), CoverList and CTDBRepair. Other readable properties: Disc, Status, Stats, Progress and the settings Lossy, Lossless, LossyFolder, LosslessFolder, Careful, EjectWhenDone and Replace (the last three plus the folders and format switches can be set). Errors such as "no disc" or "rip in progress" come back as the `hey` error text.

`tools/hey-test-rip.sh [track] [careful]` (run it on the Haiku machine) rips one track to a scratch folder, checks the result, prints the AccurateRip attributes, restores your settings and deletes the output.

## Keyboard shortcuts

- **Alt+R:** look up the album again
- **Alt+E:** eject the disc
- **Alt+1 to Alt+9:** go to the tab of the first nine drives (the **Drives** menu lists every drive, with its album)
- **Alt+,:** Preferences
- **Alt+Q:** quit

These use your Command key, which is Alt unless you've changed it.

## Troubleshooting

- **No match:** try another source, or type the details in. Rip when inserted waits for you.
- **A tool is missing:** **App > Setup assistant** shows what's needed and can install it.
- **A USB drive doesn't show the disc:** Haiku may not mount audio CDs over USB.
- **MediaPlayer shows a black video area:** that's how Haiku shows files with an embedded cover. The files are fine.
- **The drive pauses at the start of a disc:** turn on the warm-up.

## Updating and removing

CD Masher doesn't install updates itself. About once a day it asks GitHub whether there is a
newer release and, if so, shows a notification once; click it to open the download page.
**App > Check for updates** asks right away, and **Preferences > Lookup** turns the daily
check off. GitHub sees your address and the version of CD Masher, nothing else. New versions
are on the [releases page](https://github.com/ojdorson/cdmasher/releases). Install one in
Terminal with `pkgman install /path/to/the-downloaded.hpkg`. To remove CD Masher, run
`pkgman uninstall cdmasher`.

## Reporting a bug

Send bug reports and feature requests to
[development@thedorsons.com](mailto:development@thedorsons.com), or open one on the
[issues page](https://github.com/ojdorson/cdmasher/issues). A good report has:

- **What happened:** what you did, step by step, what you expected and what you got instead. Say whether it happens every time.
- **CD Masher's version:** from **App > About CD Masher**, plus the package file name from `ls /boot/system/packages | grep cdmasher` in Terminal.
- **Haiku's version:** the output of `uname -a`.
- **Your drive:** vendor, model, firmware and offset, from **Preferences > Drive Calibration**. Say how it's connected, such as SATA, IDE or USB.
- **The rip log:** **Library > Show Rip Logs** opens the folder. Attach the log of the rip that went wrong.
- **The disc:** artist, album, and the catalog number or barcode on the case.
- **A screenshot:** press Print Screen with the problem showing.

If CD Masher crashes, choose to save a report in the window Haiku shows, and attach the
file it puts on your Desktop. If a disc isn't seen or reading fails outright, also attach
`/boot/system/var/log/syslog`.

> Look through anything you attach first. Logs and screenshots can show your folder and drive names, and the system log holds details about your computer. An issues page is public, so use email for anything you'd rather keep private.
