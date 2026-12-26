# CD Masher user guide

CD Masher rips audio CDs into tagged music files, with covers, Haiku file attributes
and a record of how each file was read.

![CD Masher's main window, with a tab for each of seven drives](screenshots/main-window.png)

> **Have more than one optical drive?** CD Masher reads from all of them at the same time, with a tab for each drive, a monitor that shows every drive at once, and help for the discs Haiku fails to mount. Start with [Several drives at once](#several-drives-at-once).

## Quick start

1. Insert an audio CD. CD Masher looks it up.
2. Check the album details and cover.
3. At the bottom of the window, tick the lossless format, the lossy format or both, and choose each one's format (and the lossy quality) from the menus beside the boxes.
4. Click **Rip**. If a format has no folder yet, you're asked for one.
5. With several drives, put a disc in each one, and click **Rip** on each drive's tab. They all rip at once ([Several drives at once](#several-drives-at-once)).

Under the album details a coloured strip tells you what's known about the disc and what to do next (see [The strip](#the-strip)). A disc CD Masher has never seen gets none.

> The setup assistant opens by itself the first time you run CD Masher, and is always under **App > Setup assistant**. It lists what needs setting up (tools, folders, attributes, indexes, verification, your drive's offset and where disc details come from), says what is recommended, and either applies it for you or opens the place where you can choose for yourself. Preferences changes take effect right away.

## Disc details

CD Masher shows the likeliest release first. When there are several, the arrows beside
the details step through them, and the **Source** menu switches between them:

The menu lists the sources best first. A source you turn off in **Preferences > Lookup** isn't asked and isn't in the menu; turned on again, it is asked at the next disc, or with **Disc > Look up Album again**. The **Preferred source** is shown first when it has a match.

- **MusicBrainz:** releases, covers, composers and original years.
- **Discogs:** genre, label, catalog numbers and track titles, found by the disc's barcode or by the album's names. It needs a free token from your own Discogs account: in **Preferences > Lookup** choose **Get a token on Discogs**, sign in, choose **Generate new token**, and paste it into the token field. The token stays on your computer. Without one, Discogs is simply skipped. Discogs censors some titles, so MusicBrainz is usually better for names.
- **gnudb:** a large community database of titles. It's off until you turn it on in Preferences and enter your own email address, which gnudb asks for with every lookup. Your address is sent only to gnudb, and only while it's on. It doesn't change Haiku's own lookup when a disc mounts.
- **Haiku (CD-Text or gnudb):** the names Haiku itself shows for the disc. The match line calls them "What Haiku shows for the disc".
- **CD-Text (read when chosen):** titles stored on some discs. The match line calls them "Text stored on the disc". Works offline. It is read only when you choose it from the Source menu, because some drives spend five to ten seconds over it, and the other drives on the same controller would wait.

**Search by name…** is the last item of the Source menu, and opens the **Search by name or ID** window, for a disc nothing matched, or a single or promo that matched only on its length. Type the artist and the album or a track name, or paste a MusicBrainz or Discogs release ID or web address into the **Release ID** box, and pick the release the disc belongs to. For a disc of one to three tracks the search looks at recordings, and each row shows its release's own artist and the length of the matching track: only the releases whose track is within three seconds of the disc's track in that place are listed, with a box to also show the rest. For a longer disc it searches releases by track count. Discogs is searched as well once its token is set. Whatever you choose is remembered for that disc.

![The Source menu](screenshots/source-menu.png)

![Search by name](screenshots/name-search.png)

**Preferences > Lookup** has a checkbox for each source. A source that is turned off isn't asked and isn't in the Source menu.

![Choosing where disc details come from](screenshots/preferences-lookup.png)

Every field can be edited. The check column picks which tracks to rip, and the fields
under the list edit the selected track. Right-click the column titles to show or hide
**Composer** and **ISRC**. Check **Compilation** for an album by various artists.

**Year** is the album's first release. **This release** is the date of your pressing,
and is kept separately.

Looked-up names get ordinary keyboard punctuation, such as straight quotes, so you can
type them when searching. Accented letters and other scripts are kept.

### CD Masher remembers each disc

When you rip a disc, CD Masher saves what you decided about it: the release you picked, or your own edits to it, and the cover you chose. The next time that disc goes in, those details are on screen at once, before any lookup has answered, and even without a network. The lookups still run in the background.

- A match you picked without editing is shown under its own source. If you edited anything, the **Source** menu shows **Your edits (from previous rip)**, and your edits stay on top of whatever the lookup says, so a fixed database entry still reaches the fields you left alone.
- If the lookups now offer releases that weren't on offer when you saved, the match line says **N new matches since you saved this** and the new ones are marked **new**. CD Masher never switches to them by itself.
- **Disc > Forget saved details for this disc** starts over for the disc in front of you. **Disc > Look up Album again** (Alt+R) ignores the saved details once and looks again.
- The saved details of a disc are small files in the CD Masher settings folder, one per disc, kept until you forget them.

### Covers

![Artwork preferences](screenshots/preferences-artwork.png)

The arrows beside the cover step through the covers of all the matching releases, square ones and the largest first. Click
the cover to see it full size, where you can zoom and pan. To use your own, drag an
image file from Tracker onto it.

Covers come from the Cover Art Archive (through MusicBrainz), iTunes, Deezer, Discogs and a picture already in the album folder. Turn each on in **Preferences > Artwork**; the cover viewer says where the picture shown came from.

Lossy and lossless files each have their own cover size: the original, 1200, 1000 or
600 pixels, or none. Choose them in **Preferences > Artwork**, where **Also save the
original cover in the album folder** keeps the full picture beside the music.

To change one track's title, artist or composer, double-click it. A small window stays
open beside the main one, with **Previous** and **Next** (or Alt+[ and Alt+]) to step
through the tracks; each track shows its own details as you go.

## Formats

One lossless and one lossy format can be made from a single read of the disc. Choose them in the row at the bottom of the main window: a box and a format for the lossless files (FLAC or ALAC), a box and a format for the lossy files, and the lossy quality. Preferences > Ripping shows the same choices.

![Ripping preferences](screenshots/preferences-ripping.png)

- **Lossless:** FLAC or Apple Lossless (ALAC). Nothing is lost, so there's no quality setting.
- **WAV:** an uncompressed copy of each track, for editors, DJ software and anything that wants plain audio. It has its own box (**WAV**) at the end of the format row and its own folder in **Preferences > Library**. The tags are written in the file (an ID3v2 chunk, with the cover) and as Haiku attributes. WAV has no checksum of its own, so CD Masher also stores one of the audio in the file's **Rip:AudioHash** attribute: Pantry's **Verify rips** uses it to tell if a WAV has changed since the rip. A multi-disc album's file names carry the disc and track number, like the other formats.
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

Click **Rip**. The disc beside the status lines fills as it's read. While tracks wait their turn the **Status** column says what they're waiting for: **Waiting: read**, **Waiting: careful read**, **Waiting: Recover**, **Waiting: encode** (read, waiting for an encoder) or **Waiting: repair check**. Each file is encoded and then checked: it has to decode to the right length, and lossless files have to match the audio that was read.

![A rip in progress, with tracks waiting their turn](screenshots/rip-progress.png)

When a rip ends, a small drawing of the album's folder lists the files it saved. Click it to open the folder in Tracker. It is the lossless format's folder if there is one, and it appears after every rip that wasn't stopped, also when some tracks are in doubt or the files were already there.

A track's final status is one of:

- **AccurateRip ✔**, **CTDB ✔**, **Repaired ✔** or **Drives agree:** a database, or several drives, vouch for it.
- **AccurateRip: mismatch:** AccurateRip has entries for the track and the audio matches none of them.
- **Read cleanly:** the drive read it without trouble, but nothing could verify it.
- **Read with trouble:** the drive retried or paused, and nothing verified it.
- **Uncertain:** careful reading's own reads disagreed.
- **Failed**, **Skipped** (the files were already there) or **Silent**.

When a rip finishes, **one notification** says which drive it was, how many tracks verified, and what's left to look at. It is red only when a file didn't save. Click it to go to that drive's tab. A disc that goes straight on to a careful read or to Recover isn't finished yet, so it gets its notification at the end of the whole sequence, and a banner says what is happening in the meantime. If a rip ends with a dialog instead, its **OK** takes you to that drive's tab.

![The notification when a rip finishes](screenshots/notification.png)

- **Files that already exist:** when you rip a disc whose files are already there, a prompt asks. **Skip them** rips only the missing files, and if every file is already there it says **Nothing to rip: every file already exists** and starts nothing. **Replace** rips them all again.
- **Eject disc when done:** ejects after a rip with no failures.
- **Stop:** ends the rip. Unfinished files are removed.
- **Eject:** at the bottom left, or **Disc > Eject disc**. Quitting during a rip asks first, and **Keep ripping** is the default answer.

Each track's **Status** stays until the disc is taken out, so a redo of one or two tracks leaves the others' results in place, and the **Last rip** figures stay on a drive's tab until its next rip finishes. A disc put back in starts fresh.

Hidden audio before track 1 is offered as track 0, and isn't saved if it's only
silence.

### Choosing tracks

At first every track is ticked, and **Rip** rips them all. Once you click a track's box, only the ticked tracks are ripped: click a box to rip only that track; Command or Control click adds or removes one; Shift click selects a range. A grey check means the track comes along because you chose something around it. Right-click a track for **Only this track**, **All except this track**, **Select all tracks**, **Recover this track** and **Use another release's copy**. **Disc > Select all tracks** ticks them all again.

## Several drives at once

CD Masher was built for machines with more than one optical drive. Every drive gets its own tab, every drive can rip at the same moment, and everything that can go wrong in a stack of discs, such as a disc that won't mount, a drive that struggles or a track that won't verify, is handled for each drive on its own, without holding up the others. It has been tested with seven drives, loaded with seven discs at the same time and ripping together.

![Seven drives ripping at once: the tabs show each drive's progress](screenshots/rip-progress.png)

### Ripping a stack of discs

1. **Put a disc in every drive.** CD Masher mounts each one and looks it up. If a disc isn't noticed, see [When Haiku doesn't notice a disc](#when-haiku-doesnt-notice-a-disc).
2. **Look over each tab.** The tab in front is the drive you're working with. Alt+1 to Alt+9 jump to the first nine tabs.
3. **Click Rip on each tab.** Ripping starts at once; a tab's label shows its progress, such as "Mingus 41%". You can keep editing a disc's details on one tab while another rips.
4. **Watch them all** in the Rip monitor, the Deskbar item or the desktop widgets (see [The Rip monitor, the Deskbar item and the desktop widget](#the-rip-monitor-the-deskbar-item-and-the-desktop-widget)).
5. **Take each disc out when its notification says it is done.** Each finished rip gets one notification that names the drive, the album and how many tracks verified. Click it to go to that drive's tab. With **Eject disc when done** ticked, a disc comes out by itself after a clean rip, and you can put the next one in.

**Rip when inserted** is for one drive only. With several, a disc put in one drive could start ripping while you are busy with another, so the menu item is greyed out.

### The tabs

Each tab is named for the album in that drive. While it rips, it adds its progress. A set's discs say which they are, such as "Spiders (disc 2)". An empty drive says "No disc". When the tabs don't all fit, only the longest labels are cut, and the **Drives** menu always lists every drive with its whole album name.

Hover a tab for the drive's make and model and your own nickname for it. Give each drive a nickname in **Preferences > Drive**, where its offset, read speed and warm-up are also set: they belong to the drive, not to the disc, so each drive keeps its own.

### The Drives menu

![The Drives menu with seven drives](screenshots/drives-menu.png)

The menu is called **Drive** when you have one drive and **Drives** when you have several. It lists every drive (the check mark is the tab in front; Alt+1 to Alt+9 are the shortcuts), then holds the tray commands and **Drive preferences…**, which opens Preferences on the drive you are looking at.

- **Open all trays** (with one drive, **Open tray**) opens the tray of every drive that isn't busy. A drive in the middle of a rip is left alone: a tray can't be opened under a rip.
- **Close all trays** (**Close tray**) closes every open tray it can. A drive that refuses to close its tray by command is remembered and skipped from then on; push its tray in by hand.
- Each tab also has its own **Eject** button, and **Load** brings that drive's tray back in.

### How fast several rips go

The drives read at the same time, but how fast that is depends on your hardware. Haiku's AHCI driver gives a controller one command at a time, so drives that share a controller card can wait for each other. If a drive shares a controller with the disk your music is saved to, CD Masher lets those rips take turns instead of letting the disk stall: the Rip monitor shows an hourglass on a drive that is waiting its turn. Encoding runs on every processor thread, so it rarely holds a rip up.

### When Haiku doesn't notice a disc

With several drives, Haiku's disk system can miss a disc being put in, so the disc sits in its drive without being mounted. This was seen when seven discs went in at once: Haiku mounted three of them. CD Masher deals with it for you:

1. A tab whose drive has a disc that Haiku hasn't mounted says "Haiku hasn't noticed the disc in this drive. CD Masher is asking it to look, and will move the tray if that doesn't help."
2. CD Masher asks Haiku to look again, several times.
3. If that doesn't work, and the drive can close its own tray, it moves the tray out and back in, up to three times, resting a little longer each time, until Haiku sees the disc.

It only does this for audio discs, never in a drive that is in use, and never in a drive that has refused to close its tray by command (that drive's tray is left alone, and you push it in by hand). **Mount** and **Load** on a tab do the same at once, when you don't want to wait.

### A drive that struggles

If a drive is reading below 0.3× for 45 seconds, a strip appears in its tab: **Stop and try another drive…** lists the drives that haven't read the disc, and when you choose one it stops the rip, ejects the disc, opens that drive's tray and brings its tab forward. **Just stop and eject** only ejects. **Keep trying** hides the strip. When the tab isn't in front, or the window isn't, a notification says which drive is struggling, and clicking it brings that tab forward. A disc a drive can't read takes ten to fifteen seconds to give up and eject, which is the drive's own error recovery.

More drives also mean better rips. A track that won't verify can be tried in another drive, and **Recover** combines the readings of every drive that has read the disc. See [When a track won't verify](#when-a-track-wont-verify).

### Tips

- **Put the drives to work early.** Load all your discs first, then start the rips one after another; the first ones are already moving while you start the last.
- **Use the nicknames.** On the Rip monitor and in notifications, "Dell Internal" or "Left drive" is easier to follow than a model number.
- **A tab that still shows a disc that's gone:** some drives never tell Haiku that a disc was taken out, so Haiku keeps listing it. When you look at a tab, CD Masher asks the drive whether it still has a disc and clears the tab if it doesn't.
- **Scripting** with `hey` addresses the tab in front, so choose a tab (Alt+1 to Alt+9) before you script it.

## The strip


![A drive that struggles with a track: the strip offers another drive](screenshots/strip-struggling.png)

![When a drive has done what it can](screenshots/strip-done-what-it-can.png)
Under the tabs a strip says what is known about the disc in that drive and offers what can still help. There is one strip at a time. A disc CD Masher has never seen gets none, and a disc that verified completely gets none after a rip.

**When a disc goes in**, from your library and from what earlier tries found:

- **Already in your library, and verified.** Shows what each format holds. **Show folder** opens it.
- **In your library and verified, but not yet as MP3.** **Rip as MP3** rips the disc for the format that isn't there.
- **Already in your library: 12 of 16 tracks**, or **4 tracks in your library aren't verified.** **Rip the N missing or unverified** reads only those.
- **3 tracks didn't verify last time. Try them in this drive?** For a drive that hasn't read the disc yet. **Try in this drive** reads those tracks plainly, and goes on by itself if they still don't verify (see [When a track won't verify](#when-a-track-wont-verify)).
- **N tracks still didn't verify**, for a drive that has read the disc. If it only read it plainly, **Try careful reading here**. If it has done what it can: **This drive has done what it can with this disc**, with **Another drive…**, or **Recover** when it's your only drive left.
- **This is the best we could do.** Every drive has tried. It says how audible the doubtful spots are likely to be.
- **An earlier try left notes for N tracks, but their files aren't in the library.** **Rip the whole disc**.

**More…** on a strip that has notes offers **a different copy of the disc**, for a replacement or a second pressing, and **forget what was learned**.

**When a rip ends**, from what it found:

- **N tracks didn't verify, though the rest of the disc did.** **Redo problem tracks** (a careful read) and **Another drive…**.
- **N tracks couldn't be confirmed: the two reads disagreed.** The best copy is saved; listen to it before you keep it.
- **None of the tracks match a database…** or **No database knows this disc.** The drive reported no errors, and **Check by careful reading** reads the whole disc twice to check it. After a careful read that agrees: **Read without errors.**
- **Recover (N)**, when it's your only drive.
- **N files didn't save.** **Retry failed encodes** encodes them again from the kept audio.

**While a rip runs**, a banner explains each automatic step (for example "The plain read matched 12 of 14 tracks; 2 still in doubt. Recovering by rereading…"), and a **struggling drive** gets its own strip: **This drive is having a hard time with this disc.** **Stop and try another drive…** stops the rip, ejects the disc, opens the tray of the drive you choose and brings its tab forward. **Keep trying** hides it.

## The Rip monitor, the Deskbar item and the desktop widget

With several drives ripping (see [Several drives at once](#several-drives-at-once)), the **Rip monitor** shows all of them at once. Open it from **Window > Rip monitor** (Alt+M). Each drive has a disc that fills as it rips, with the percentage in its middle, the drive's nickname, the album, and the reading and encoding speeds. At the bottom, under a rule, are the totals: how many are ripping, the combined speed and how many tracks are done.

![The Rip monitor](screenshots/rip-monitor-column.png)

- **A mark on the disc** says where it stands: a check for done, an exclamation mark for done with problems, a question mark for not responding, an hourglass for waiting its turn behind another drive on its controller, an eject symbol for an open tray, a square for stopped, and two circular arrows while a track is being recovered.
- **Hover a disc** for the drive, the album, the time left and how many tracks are done. **Click a drive** in the window to bring its tab forward.
- **Right-click** for the layout (**Column**, or **Blocks** with the disc above its text), **Drive and album names** (turn it off for just the discs and their speeds) and **Colour of this drive's disc**: twelve colours, or **Other...** for the colour chooser. The colour is remembered for that drive model.

The same view can sit on the desktop. **Window > Desktop drive replicants…** opens a window with it; drag the small handle at its lower right onto the desktop. Each widget remembers its own layout and look: right-click for **Show CD Masher**, the layout and names choices, **Light text**, **Dark text** or **Panel background** (pick whichever reads best on your wallpaper), **Show or hide drag handle** and **Remove from the desktop**. A widget shows its drives as empty once CD Masher is quit.

![The desktop drive replicants window](screenshots/replicant.png)

**Window > Show in Deskbar** adds a small disc to the tray. It's grey with no disc, silver with one, and its rim fills in blue as a rip goes, then turns green when it's done or orange if something needs a look. Click it to bring CD Masher forward (it's started if it isn't running); right-click for **Rip**, **Eject** and **Remove from Deskbar**.

![The Deskbar item](screenshots/deskbar-item.png)

The Deskbar item and the widget load their code from the installed CD Masher, so they need it installed (not just run from a build folder).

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

An offset only makes tracks begin where they should. An offset doesn't repair read errors, and it doesn't show that a rip was accurate. The
few samples that fall outside the disc's audio are saved as silence.

### Drive report

**Drive report…** at the bottom of the **Drive** menu, and at the bottom of **Preferences > Drive** (**Report on all drives…** when you have several), shows what CD Masher knows about your drive or drives: its make, model and firmware, how it is connected, its offset and where it came from, the read speed and what calibration found, and a summary of the rips you made with it (how many tracks AccurateRip and CTDB verified, and how fast it read). It has no names, folders or disc titles. **Copy** puts it on the clipboard, and **Open an issue on GitHub…** opens a new issue with the report filled in, for you to read and send yourself. Nothing is sent unless you do. Reports from many drives show which ones work well.

### Read speed

A drive left to its own default can swing between speeds and stall. On the **Drive** tab of Preferences, choose one of the speeds the drive supports, or choose **Calibrate this drive…** (with an audio CD in it) to have CD Masher read part of the disc at a series of speeds and pick the fastest that runs cleanly without changing the audio. It takes about a minute. The speed is set before each rip and put back after. **See calibration…** shows what the test found: the date, the speed chosen and what the drive achieved, its own default, any stalls, how long the first read took after the disc settled, whether it caches reads, and whether it can read to the end of the disc.

### Warm-up

Some drives pause if they've been idle. **Warm up the drive before ripping** gets those
pauses out of the way first. It's set for each drive.

### Careful reading

Use **Careful reading** for the discs you care most about, or worn ones. It reads
through paranoia, confirms where each track starts and ends, then reads the track again
and compares. It takes much longer. A track it can't confirm is saved, marked
**Uncertain**, and the disc isn't ejected. Listen to it before keeping it.

If ordinary reading has trouble, such as a failure, retries or long pauses, CD Masher
reads those tracks again with Careful reading on its own, unless a database already
vouched for them. That replaces their files. A track the drive stopped answering on is left
out, since another careful read would only stall it again.

> Careful reading shows that separate reads agree. It can't catch a drive that returns the same wrong audio every time. That is what the databases are for: after each rip, CD Masher compares every track with AccurateRip and with the CUETools Database (CTDB), when they know the disc (both can be turned off in Preferences > Verification). A track that matches either is known to be accurate. Both databases leave out a little audio at the very start of the first track and the very end of the last (AccurateRip about 0.07 seconds, CTDB about 0.13), because drives disagree there, so a match vouches for everything else. Only the disc's table of contents is sent.

![Verification preferences](screenshots/preferences-verification.png)

### Repairing a damaged track

If a track matches neither AccurateRip nor CTDB, and CTDB knows the disc, CD Masher downloads its recovery data and tries to correct the track (damage up to about 40 sectors in a row). It only keeps a repair that then matches the database, and a repaired track is checked against AccurateRip again, so it can count as verified by both. It says so in the status, the rip log and the file's `Rip:Repaired` attribute. This needs the whole disc ripped in one go. Turn it off in **Preferences > Verification**.

### Several drives

More drives give CD Masher more to work with: each drive has its own offset and settings, a track one drive can't read cleanly may read cleanly in another, and **Recover** combines the readings of every drive that has read a disc. Tabs, trays, mounting and what to do about a struggling drive are in [Several drives at once](#several-drives-at-once).

### When a track won't verify

CD Masher doesn't leave you with a question. After a plain read it works down this list on its own, and tells you each step in the banner:

1. **A database vouches for it.** Done.
2. **The drive had trouble reading it** (retries, pauses, a failure), and no database vouches for it: it is read again carefully, whatever the number of tracks.
3. **Nothing vouches for it, and the read was clean.** It is saved as **Read cleanly**. If other drives found it doubtful, or you're trying it in a new drive, the steps below carry on.
4. **Another drive.** The strip offers the drives that haven't read the disc. In a new drive, **Try in this drive** reads the tracks plainly first. If they still don't verify, and a database can judge this disc, **Recover** starts by itself, combining the readings other drives saved with this drive's. If no database can judge the disc, a careful read follows, and that is the end.
5. **A drive that has already read the disc** stops after a careful read: it would read the same sectors the same way. The strip offers another drive, or **Recover** when it's your only one.
6. **The best we could do.** When every drive has tried, the strip says so, with how audible the doubtful spots are likely to be.

A few things make this work:

- **A database that can't judge.** A disc whose only database entry is another pressing (most tracks match nothing) says nothing about a misread, so its entry is ignored for these decisions. The database has to vouch for at least half of the disc.
- **A replacement or polished disc.** When a drive that has read the disc is told to rip it again, the question has **Rip only those tracks**, which reads just the tracks that didn't verify, plainly first, and verifies them against the databases.
- **Read cleanly isn't verified.** A plain read can't see a drive returning slightly wrong audio without an error. Two reads agreeing is evidence, so **Read without errors** after a careful read is worth more.
- **Recover** reads a track three times in full and rereads each doubtful sector up to twelve rounds, keeps every competing reading and tries combinations against AccurateRip and CTDB (including CTDB's checksum of the whole track). Put the disc in more drives to add their reads; the readings other drives saved are used. When three or more drives of different makes read every sector alike, the track is marked **Drives agree**, which is evidence of its own, but only when no database has other people's rips of that track. If CTDB has rips of it and none match, drives that agree are probably all misreading the same damaged spot, and ripping the whole disc in one go may repair it from CTDB's recovery data.
- **Use another release's copy** (right-click a track) finds the same recording on another album you have ripped and verified (lossless first), and replaces the track after you confirm. The new file gets this album's tags and is marked Substituted. It may be a different master than the disc's own.
- **The report** says how likely the doubtful sectors are to be heard: a click or gap, a faint tick, or unlikely to be audible.

If it still doesn't verify, the best copy is kept and its trouble spots are saved in a small record (Library > Tracks that didn't verify). The strip brings the notes back when the disc returns. Once a week CD Masher also looks the track up again from the saved sector checksums, without the disc, in case someone has since submitted a matching rip; this can be turned off in Preferences > Verification. Records older than a year, or beyond 200 MB, are offered for removal.

If no track of a disc matches a database, CD Masher notes it quietly: the disc is probably a pressing the database lacks. If most tracks match one pressing and a few don't, it rips those again silently when that pressing is well confirmed, and asks first when it isn't. A drive that isn't in AccurateRip's list can find its own offset: **Preferences > Drive > Detect from a disc**.

### ReplayGain

With **Include ReplayGain tags** on (Preferences > Ripping, on by default), every file gets track ReplayGain tags and, when all of an album's tracks were ripped together, album tags too, in every format (Opus also gets the R128 tags players expect). The audio itself is never changed.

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
- Tracks AccurateRip or CTDB verified, that didn't match them, or that are suspect
- Tracks read carefully, directly from the drive, or without offset correction
- Rips from the last 7 or 30 days
- Which drive read them

Every file gets a verdict from each database, in `Rip:AccurateRip` and `Rip:CTDB`:

- **Verified:** an entry matches.
- **Mismatch:** the database has entries and none match, but the track was read cleanly. Often your disc is a pressing nobody has submitted.
- **Suspect:** none match and there is a reason to doubt the track: another track of the disc did match, the read had trouble, or a second read disagreed.
- **Not in database:** the database has nothing for this track or disc.
- **Not checked:** the check was off, or the database couldn't be reached.

A query only finds files on drives that have the indexes.

### Updating tags from attributes

Changes you make to attributes in Tracker don't reach the tags inside the files.
That's the job of **Pantry**, CD Masher's companion for managing the library
(**Library > Open Pantry**, or github.com/ojdorson/pantry).

### Tracker columns

Arrange one album folder the way you like, close it, and copy its layout in
**Preferences > Library**. New album folders get it, and **Library > Apply music column
layout** gives it to existing ones. Only album folders are changed: folders of audio files that belong together. An artist's folder, or one of loose tracks from different albums, is left alone.

### What CD Masher keeps on disk

Beyond your music, CD Masher keeps a little, and cleans up after itself each time it starts. What it keeps is what can't be fetched again.

- **Records of tracks that didn't verify** (the readings Recover works from, in your settings folder): a year, then you're asked. These are the one thing that can't be made again.
- **Rip logs** (the cache): 30 days, or a year for logs that mention trouble.
- **The drive log** (your settings folder, a history of each drive's rips): a year.
- **Cover pictures** (the cache): 30 days, and at most 200 MB. They're fetched again.
- **Answers from the web** (the cache): two days.
- **Kept audio of a failed encode**: 30 days.
- **Working files**, in a hidden folder at the top of the music drive and in the cache: removed at launch, since nothing can be using them then.

CD Masher writes your settings and its records to a temporary file and moves it into place, so a crash or a full disk while it saves can't lose them. It also creates a file's attributes one thread at a time, which keeps several rips from stressing the filesystem together.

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

## The menus

- **App:** Preferences, Setup assistant, User Guide, Check for updates, About, Quit.
- **Disc** (the disc in the tab in front): Look up Album again, Select all tracks, Eject disc, Rip when inserted (one drive only), Retry failed encodes, Forget saved details for this disc.
- **Library:** Indexes and attributes, Tracks that didn't verify, Look again at unverified tracks, Apply music column layout, Open Pantry, Queries, Show Rip Logs.
- **Drives** (**Drive** with one drive): every drive, with its album, then Open tray and Close tray (Open all trays and Close all trays with several drives), then Drive preferences, then Drive report (Report on all drives with several).
- **Window:** Rip monitor, Show in Deskbar, Desktop drive replicants.

## Keyboard shortcuts

- **Alt+R:** look up the album again
- **Alt+E:** eject the disc
- **Alt+1 to Alt+9:** go to the tab of the first nine drives (the **Drive** or **Drives** menu lists every drive, with its album)
- **Alt+M:** the Rip monitor
- **Alt+,:** Preferences
- **Alt+Q:** quit

These use your Command key, which is Alt unless you've changed it.

## Troubleshooting

- **No match:** try another source, or type the details in. Rip when inserted waits for you.
- **A disc is in the drive but isn't mounted:** wait a moment, because CD Masher retries and, if the drive can close its tray, cycles it to make Haiku look (see [When Haiku doesn't notice a disc](#when-haiku-doesnt-notice-a-disc)). You can click **Mount** to do it at once. If it still doesn't mount, open the tray and close it again by hand. When you put in many discs at once, Haiku can take a few minutes to mount them.
- **The strip says a disc's notes have no files:** an earlier try of this disc left notes, but its files aren't in your library folders (you moved or deleted them, or the folder changed). Nothing is wrong with the disc; **Rip whole disc** rips it again.
- **A drive's tray won't close when asked:** some drives can't close their tray by command. Push it in by hand. CD Masher never moves the tray of such a drive just to make Haiku notice a disc.
- **A tab still shows a disc that's gone:** it clears itself when the drive says its tray is empty or when the rip ends. Click the tab to look again at once.
- **A track says "Read cleanly" and not "AccurateRip ✔":** the drive read it without trouble, but no database could vouch for it. That's normal for a disc the databases don't have. **Check by careful reading** (on the strip) reads it twice and compares.
- **A drive is very slow on one disc:** the strip in its tab offers to eject the disc for another drive. A disc that is slow in every drive wants cleaning, from the centre outwards.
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
- **Your drive:** vendor, model, firmware and offset, from **Preferences > Drive**. Say how it's connected, such as SATA, IDE or USB.
- **The rip log:** **Library > Show Rip Logs** opens the folder. Attach the log of the rip that went wrong.
- **The disc:** artist, album, and the catalog number or barcode on the case.
- **A screenshot:** press Print Screen with the problem showing.

If CD Masher crashes, choose to save a report in the window Haiku shows, and attach the
file it puts on your Desktop. If a disc isn't seen or reading fails outright, also attach
`/boot/system/var/log/syslog`.

> Look through anything you attach first. Logs and screenshots can show your folder and drive names, and the system log holds details about your computer. An issues page is public, so use email for anything you'd rather keep private.
