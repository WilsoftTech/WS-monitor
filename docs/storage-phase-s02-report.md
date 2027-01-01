# Phase S02 Report — Wilsoft Storage Intelligence

**Status: COMPLETE, AWAITING REVIEW**

Date: 2027-01-01. Branch `phase-02`, Blood 0.0.29 (unchanged).

## 1. Summary

The Storage page now lists each physical disk with its connection, drives and activity, and opens a details view with identity, USB link and partitions. It notices disks being connected and removed without a restart.

All 107 automated tests pass. The live checks pass on an internal NVMe SSD and a SanDisk Cruzer Blade USB stick.

Removing and reconnecting the USB stick was also detected correctly. See section 6.

## 2. Scope delivered

| Planned in S01 | Result |
|---|---|
| Model joining disks, partitions, volumes, letters and filesystems | Done, including spanned volumes (tested with invented data) |
| Identity rules | Done: duplicate and filler serials, replacement, moved port, changed letters |
| Arrival and removal events | Done. Tested with the USB stick |
| USB port matching and link speed | Done. The stick was found on hub port 5 at 480 Mbit/s |
| Storage overview and disk details pages | Done |
| Discovery on a background task | Done, on a task separate from the CPU and memory readings |

## 3. How it works

1. Windows notifies the bridge, which only raises a counter.
2. The storage task sees the new count, waits for 0.7 s of quiet (3 s at most), and reads every device again.
3. If the count moves during that pass, the pass is repeated, up to three times. Disk numbers can be reused, so a mixed picture could attach a volume to the wrong disk.
4. The new picture is compared with the old one to produce the change list.

Disks are not polled on a timer. Besides notifications, a pass starts on Refresh, or when the regular drive list shows a new letter, size or ready state.

## 4. Identity

A disk is recognised by bus, vendor, model, serial number and capacity together. The serial number is not trusted if it is under 4 characters, one repeated character, contains unreadable bytes, or is shared by two connected disks. Such a disk is recognised only by its position, and its details page says so.

## 5. Test results

| Check | Result |
|---|---|
| `blood check`, `blood lint` | Pass, 0 findings |
| `blood test` | 107 passed, 0 failed (85 before, 22 new) |
| `storage_probe --check` | 22 passed, 0 failed, 1 skipped (NVMe checks on the USB stick) |
| `wilsoft_monitor_cli --check` | 11 passed, 0 failed |
| Sanitizer stress of the bridge | No reports over 60,750 device paths, with two threads starting and stopping the watch. 77 handles before and after |
| Discovery time | 6 to 74 ms, and 240 ms just after the stick was reconnected |

Resource use with the Storage page open, one 15-second run each:

| Build | Working set | Private memory | CPU, one core |
|---|---|---|---|
| Phase 02 | 153.5 MiB | 172.5 MiB | 2.87% |
| S02 | 140.0 MiB | 168.7 MiB | 2.68% |

The differences are within run-to-run variation. They show no added cost, not an improvement.

One defect was found by looking at the running window and fixed: drive cards did not show their filesystem, because one list wrote `C:` and the other `C:\`. A test now covers it.

## 6. Removal and reconnection test

Run with `storage_probe --watch`, which shares its watch, debounce and comparison code with the desktop program. The USB stick was removed once and reconnected once.

| Step | Windows events | Reported |
|---|---|---|
| Removal | 2 | `Removed: SanDisk Cruzer Blade D:\` |
| Reconnection, 45 s later | 2 | `Reconnected: SanDisk Cruzer Blade D:\` |

Each step produced one report, although Windows sent two events. The stick was recognised by its serial number and came back with the same port, speed, partition and letter. The same sequence was not watched in the desktop window.

## 7. Limits

- A failing disk can hold a query for many seconds. The window and other readings continue, but closing the app waits for that query.
- A change appears after the quiet period plus up to one sampling interval (1 s by default, 5 s at most).
- Changing only a volume's label is not noticed until Refresh.
- The change list lasts for the session and holds 20 entries.
- Not tested: USB 3 devices, external hubs, card readers, UAS enclosures, spanned volumes, BitLocker-locked volumes.
- The interface was checked at 150% scaling, dark theme only.

## 8. Needed before S03

| Item | For |
|---|---|
| Decision on a small elevated helper | ATA S.M.A.R.T. |
| A SATA disk, and permission to install a comparison tool such as smartctl | Checking health values |

NVMe health needs none of these and could be delivered first. S03 has not been started.
