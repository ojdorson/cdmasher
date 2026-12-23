# Workarounds for Haiku problems

Each entry: what we do, why, where, what to check before removing it. Unwind an entry only
after a Haiku build with the fix is on the Dell **and** its test passes. Bug reports and
analyses: the ahci report (ahci, the panics) and the Haiku bug reports, kept next to the project.

## 1. Rips take turns on a controller shared with the output disk (beta2-8)
- **What:** `BusOf`, `TakeBus` and the queue in `_StartRip` (MainWindow.cpp) let only one rip run
  at a time per controller that also holds the output disk; `EncodeSlots` caps simultaneous
  encodes.
- **Why:** Haiku's ahci driver allows one command per controller (`hba_queue_size` 1). Two
  internal drives together read at about one drive's speed, and with two rips plus encoders
  writing to the SSD on the same controller, SSD writes hung and needed a reboot.
- **Unwind when:** ahci issues more than one command per controller. Re-run the concurrent-rip
  tests (2, 4, 6 albums; drive-log.txt has the speeds) and the SSD-write hang case before
  dropping the queue. Notes: `docs/multi-drive-notes.md`.

## 2. Tools start through load_image, not posix_spawn with file actions (2026-11-30)
- **What:** `Launch()` in Process.cpp swaps fds 0-2 under a lock and calls `posix_spawnp` without
  file actions (which makes Haiku use `load_image`). The app must never write to stdout.
- **Why:** posix_spawn with file actions copies the team with `vfork()` and the copy can
  deadlock in `malloc()` on a lock another thread held. It hung a real rip.
- **Unwind when:** Haiku's vfork/posix_spawn no longer deadlocks. Test: the 16-thread launch
  stress test (old code hung at once; current code 12000/12000).

## 3. Disc reads go through a per-thread, permanently wired area (2026-12-20, beta3-6)
- **What:** `ReadFrames` (Reader.cpp) reads into a `create_area(..., B_FULL_LOCK)` buffer owned
  by the reading thread and copies the frames to the caller's buffer.
- **Why:** two kernel panics, `unlock_memory_etc(): Failed to unwire page` from
  `cleanup_temp_sg` in `scsi_sync_io`, hit reader threads while several drives were ripping
  (hrev60633, one in WarmUpDrive, one in ReadTrackDirect). In both, the failing address was the
  page-aligned start of the heap buffer being read into. **The workaround is a guess**; whether
  it works is measured by ripping several discs at once without a panic.
- **Unwind when:** the cause is fixed in the kernel/scsi bus manager. Then read straight into the
  caller's buffer again (saves one copy per read). If it still panics with the workaround, the
  bug is not about heap memory: remove nothing, add the new trace to the report.

## Fixes made after the panics that are NOT workarounds (keep them; nothing to unwind)

### A drive tab ends its rip thread before it is deleted (2026-12-20, beta3-5)
- **What:** `~DiscPanel` sets `fCancel` and waits for `fRipThread`.
- **Why:** first thought to avoid freeing memory under a read in flight (the first panic).
  Whether or not that was the cause, the thread holds a reference to the panel's cancel flag, so
  deleting the panel under it was a use-after-free.

### Settings are flushed before they replace the old file, with a .bak fallback (2026-12-20, beta3-5)
- **What:** `Settings::Save` (Settings.cpp) syncs the new file, keeps the previous one as
  `CDMasher_settings.bak`, then renames. `Load` falls back to the `.bak`.
- **Why:** after the first panic CD Masher's settings came back as defaults (the setup assistant
  returned, folders and drives were gone). Probably the file was renamed into place but its data
  never reached disk. This is plain crash resilience.

## Haiku facts the code relies on
- `BVolumeRoster` must stay a member (`fVolumes`) or disc detection stops.
- A drive can end up refusing `READ CD` after tray events until it is reset (ahci probe reads
  the signature too early). The app can only retry and report; see the ahci report.

## 4. A disc Haiku never noticed is made to be noticed (2026-12-22, 1.0)
- **What:** `HealUnmountedDisc` (MainWindow.cpp), with `DiscIsAudio` and `CycleTray` (DriveInfo.cpp). When a drive has a disc and Haiku hasn't mounted it after the plain retries, the tray is cycled up to three times with rests of 3, 8 and 15 s, mounting after each. Used by the drive-list thread, Mount and Load. Only for audio discs, only in a drive whose tray `LoadTray` can close, never in a claimed drive.
- **Why:** with seven discs inserted at once Haiku's disk device manager missed four of them: `BDiskDevice::HasMedia()` stayed false while the drive answered TEST UNIT READY, READ TOC and `B_GET_MEDIA_STATUS`, and the syslog had no "Media changed" line. Mounting by hand with `mount -t cdda` worked. A tray cycle makes Haiku log "Media removed" and then "Media changed" and mount the disc.
- **Unwind when:** a Haiku build mounts all seven discs inserted at once with no tray cycle. Test: insert seven audio discs together and watch `df`; the log should have a "Media changed" line for each drive.
