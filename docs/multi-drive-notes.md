# Multi-drive work notes (working file, not for release)

Goal: one window, one tab per optical drive with a disc, each tab a full disc view; rips run
at the same time; user can name drives.

## Done and tested on the Dell (four drives: 2 onboard SATA, 2 on an ASM1166 card)
- Stage 1: `MainWindow` split. `DiscPanel` (a BView) holds everything per disc; `MainWindow`
  holds menus, tabs and shared state. Single-drive rip tested through `hey` (saved 1 track).
- Stage 2: tabs. `MainWindow::_SyncPanels` adds a panel for each drive with a mounted CDDA
  volume, removes one when its drive empties (unless ripping / showing a rip outcome), orders
  tabs by device path (numeric compare), hides the strip with one tab. Drive list comes from a
  thread (INQUIRY can take seconds). Labels: model + disc title (+ % while ripping).
- Shared dialogs (preferences, library, setup, guide) belong to the window (`PanelShared`);
  their replies reach the window and go to the front tab. Preference changes go to every tab.
- Per-drive claim lock (`ClaimDrive(device)`).
- Disc > Close empty trays: START STOP UNIT (load) on each drive without a disc, wait for
  media, then `MountAudioCD()`. Works on the three 5.25" drives; the laptop-style drive
  (HL-DT-ST GUD0N, scsi/0/2) answers "invalid field in CDB" (key 5, asc 24): can't be closed.

- Stage 3: simultaneous rips. Scratch files are per drive (`work/<device tag>`,
  `retry/<device tag>`), the tray aggregates every disc (`TraySetProgress(owner, ...)`:
  average while ripping, "N discs"), tab labels show a % while ripping. Tested: three discs
  ripped at once from three drives.
- Drive names: Preferences > Drive has a Name field per drive model (saved in `drive names`);
  tab labels use it, else the model's last word.

## Changes after OJ's review (Dec 13)
- A tab per detected drive, kept when the drive is empty (removed only after two missed looks
  and when not busy). The drive list and tray state refresh in a thread; `fMisses` debounces.
- The ⏏ button per tab: Eject with a disc; for an empty drive "Load" (tray open, drive can
  close) or "Eject" (opens it); "Mount" when a disc is in but Haiku hasn't mounted it (it then
  re-mounts, and if that fails cycles the tray). Whether a drive can close its tray is learned:
  one harmless load command per drive per run; a refusal (5/xx) is saved ("drive no close").
- Disc menu: Open all trays (skips busy drives), Close all trays, Rip when inserted (checked,
  disabled with more than one drive; Preferences says why). Eject when done is a checkbox beside
  the Eject button, per drive, also on Preferences > Drive.
- Output choices live in Preferences; each tab shows "Saving: ..." (click opens Preferences).
  The old per-tab controls are kept hidden as the tab's copy of the settings (kMsgPrefsSet still
  updates them). Careful reading's checkbox is hidden too (Preferences > Drive keeps it).
- Status line under "Saving", showing stats after a rip (live figures in its tooltip).
- Raw SCSI tests can make Haiku lose a disc (the volume vanished from scsi/0/3 after my tests
  while raw reads still worked); an eject + load brought it back. Calibration should do the same
  or call `Mount` afterwards.

## Gotchas found
- Dependencies: the Haiku makefile does not rebuild files when only a header changes. After
  editing MainWindow.h, `rm objects.*/*.o` first, or odd crashes follow.
- `BTab::~BTab` deletes its view even when the view is still in a window: give each tab a
  box and take the panel out before deleting the tab.
- A panel moved between tabs gets `AttachedToWindow` again; set-up is guarded by `fStarted`.
- Unhandled messages climb from panel to window and would loop; `fForwarding` stops that.

## Questions for OJ
- Preferences: changes reach every tab; per-tab state not derived from Settings (e.g. what
  you typed in the fields) is untouched. OK?
- "Rip when inserted" countdown pauses only when you click in the tab in front.
- A tab showing a rip outcome stays after its disc is ejected (until the next disc in that
  drive or restart). Want a close button?
- Tab label uses the drive model's last word (GH40L); drive naming not done yet.

## Dec 13 evening: storage and speed findings (see also drive-calibration-notes.md)
- Two internal optical drives together read at about one drive's speed; the card's two drives
  don't slow each other. Cause (probably): Haiku's ahci driver, one command per controller.
  Report and patch: `~/Claude Projects/Haiku/ahci-report/`, working folder `../ahci-patch/`.
- With two internal drives ripping and encoders writing to the SSD on the same controller,
  writes to the SSD hung (all encoders sat idle with files unfinished); reboot needed.
- Built in beta2-8 as a workaround: rips take turns on any controller that also holds the output
  disk (`BusOf`, `TakeBus`, queue in `_StartRip`), one shared cap on simultaneous encodes
  (`EncodeSlots`), and the album artist's old name is replaced by the new inside each track's
  artist (`_ApplyArtistChange`, 1.5 s after typing stops).
- Plan after the drives move to the card:
  1. rip 2, 4, then 6 albums at once; compare speed with solo speed (drive-log.txt has it);
  2. if clean, build **staging** as a setting (off by default): encode to a work folder on
     the boot disk (cache), then copy finished tracks or albums to the music disk with their
     attributes, so an album appears in the library only when complete and encoders never wait
     on a slow or busy disk. Needs a cross-disk copy that keeps attributes, space on the boot
     disk, and care for retry/partial files. Does not speed up two drives on one controller;
  3. the ahci patch stays a side project unless the card also shows contention.
- Other ideas waiting: edit several tracks at once (select rows, Artist/Composer apply to all,
  mixed values shown as "(different)"), "Replace in tracks..." command, per-controller queue
  could learn from measurements instead of "the output disk's controller".

## Dec 13 night: rip monitor and its desktop widget (beta2-9, -10)
- `RipMonitor.{h,cpp}`: one drawing function (`DrawMonitorRows`) used by the window and by the
  desktop widget; rows come from `DiscPanel::Snapshot()` each second (`MainWindow::_UpdateMonitor`),
  the window opens itself when a second rip starts (once per run of rips).
- Window menu: Rip monitor (Alt+M), Rip monitor on the desktop..., Show in Deskbar, Desktop replicant.
- `MonitorWidget`: a replicant like the tray widget (no background, light / dark / panel styles,
  handle, right-click menu); registers with the app (`kMsgMonitorWidgetRegister`), the app pushes
  rows to registered widgets (`MonitorWidgetPush`). Resizes itself with the number of rows.
  Not yet tried on the desktop (needs a free instance of the app).
- Lesson: a CD Masher started from the Deskbar menu shows up in `ps` under
  `/boot/system/data/deskbar/menu/Applications/CD Masher`; grep for "masher", not "apps/CDMasher",
  and never run a second instance (hey answers from whichever it finds, and settings get mixed).
- Rip-end alert is asynchronous and names the album, drive and the tracks that failed.
