# Read-Only Surface Scan: Design

**Status: built and approved. Phase S04 is closed; see `storage-phase-s04-report.md`. Two quick scans and two full scans of real disks have finished, another was stopped by the user, and in another the disk was unplugged.** For development use only, like the rest of the helper. Written 2027-01-01 for Phase S04. Code: `storage/scan.blood`, `scan_worker.blood`, `ui/scan_card.blood`, `elevation_native.c`, `storage/helper/`.

## What it does

Reads blocks of a disk, discards the contents, and shows which could not be read and how long the others took. It writes nothing and repairs nothing.

| Mode | Reads |
|---|---|
| Quick | 4,096 blocks of 1 MiB, spread evenly from the first to the last |
| Full | Every block |

## Who does what

```text
desktop app (standard user)                 helper (administrator)
  1. user picks a mode and presses Scan
  2. creates a one-use pipe, asks Windows ►  3. opens the disk for READING ONLY
  5. checks the sender and the disk    ◄───  4. sends the disk's identity
  7. checks each record against the plan ◄─  6. reads one block, sends one record, repeats
  8. Cancel closes the pipe            ───►  9. cannot send, so it ends
```

A record holds the step, offset, length, Windows error and time. **Disk contents never leave the helper.** All arithmetic on records is in Blood, without elevation.

## Changes to the helper

| Decision | Reason |
|---|---|
| A scan mode in the existing helper, not a second program | `AGENTS.md` allows only `storage/helper/` to run as administrator, and there is one file to sign |
| The scan opens its own handle with read access only | Windows then refuses writes, whatever the code asks. The health mode cannot have this protection; the scan can |
| New protocol version `2`, with one added argument: `quick` or `full` | The health request keeps its exact form. No offset, length or path is accepted |
| No commands over the pipe. Closing it is the only signal | The elevated side has nothing to parse |
| The helper works out the blocks itself, and the app works them out again | A record that differs from the app's plan stops the scan |
| The 25-second limit becomes a limit per read for this mode | A full scan can take hours. If the app disappears, the next record fails and the helper ends |

Each read is unbuffered and can be cancelled. After 10 seconds without an answer it is cancelled and recorded as unanswered. If the cancellation is ignored for 5 more seconds, the helper reports the block as unanswered and ends. The app stops waiting after 30 seconds without any record.

## Rules

1. A scan starts only when the user presses the button. It never starts by itself or repeats.
2. If the disk shows a health warning, the page recommends a backup first.
3. One scan at a time, and no S.M.A.R.T. reading during it.
4. A failed block is read once. Repeated attempts strain a failing disk.
5. The scan stops when the disk disappears, when Windows refuses a read for another reason, or when a record does not match.
6. It also stops after 100 problem blocks, or 3 unanswered in a row.
7. Any disk may be scanned, including the one Windows runs from. That page adds a note that the computer may feel slow.
8. The last scan of each disk stays on its page until the next scan of that disk, or until the app closes. A scan that never started, for example because permission was declined, leaves the earlier result in place. Nothing is saved to a file.
9. When a scanned disk is unplugged, its page closes, so the Storage page shows the result and figures instead, and opens at its top, where they are. The map returns with the disk.
10. While a scan is open, the app (not the helper) asks Windows not to sleep by itself. See "Sleep" below.

## Sleep

The app holds a Windows power request from the moment the helper connects until the scan is closed. Windows drops it if the app ends. The screen may still turn off. The limits are [documented by Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-powersetrequest), and the page mentions them during a scan:

- Closing the lid, the power button and the Sleep command still put the computer to sleep.
- On battery, computers with Modern Standby drop the request 5 minutes after the normal sleep time.

If Windows refuses the request, the scan runs without it. A live scan on battery ran past the sleep time; see "Live full scan of the Windows disk". What happens to a scan when the computer does sleep has not been tested.

## Wording

| Situation | Text says |
|---|---|
| Full scan, no errors | Every block could be read. Never "healthy" |
| Quick scan, no errors | No errors in the blocks sampled, and the rest was not read |
| Any unreadable or unanswered block | Problems found, with counts, and advice to back up |
| Stopped early | How far it got. Never a verdict on the disk |

The page also shows the time taken, counted from when the disk was ready, without the wait for permission. It was added after the first two live scans below, so they lack it.

Response times are shown, not judged: slow is not bad. A flash disk may answer quickly for blocks that hold no data, without reading its memory cells. Through USB, an error can come from the cable or enclosure, and the page must say so.

## Built so far

| Part | State |
|---|---|
| Block planning, for disks up to the Windows size limit | Done |
| Record parsing and checking against the plan | Done |
| Surface map of up to 512 squares, totals, percent | Done |
| Result and warning texts | Done |
| Helper scan mode, pipe reader in the app | Done |
| Scan card, map and Stop button | Done |
| Live test | Quick scan done on two disks, full scan on two, Stop and unplugging on one. The rest is listed under "Not tested" |

## Test results

The real launcher and the real helper code were run against each other with AddressSanitizer and UndefinedBehaviorSanitizer. A file stood in for the disk, its identity queries were invented, and neither administrator rights nor the consent prompt was involved. No memory errors were reported.

| Case | Result |
|---|---|
| Full scan of 700 MiB and 512 bytes | 701 records that cover every byte once |
| Writing through the scan's handle | Refused by Windows (error 5) |
| One unreadable block | Recorded, and the scan went on |
| Cancel | The helper ended within 31 ms |
| Helper killed during a scan | Reported, with the records received so far |
| Helper that never connects | Reported |
| Helper silent during a scan | The app gave up 30 s after the last record in three timed runs. One earlier run took 100 s in total; the cause was not found and it did not recur |
| Read that cannot be cancelled | Recorded as unanswered after 15 s, and the helper ended |
| Health reading through the same launcher | Still answers. Its disk part was not exercised here |
| Stay-awake request (added later, same method) | Windows reported the system as required during a scan, and not before or after it. This held for a full, a stopped and a failed scan. 60 launches after a warm-up: handles 323, then 324 |
| 125 launches, scans and failures mixed | Handles went from 322 to 323 and stayed there |

The real helper refused four malformed command lines, and ended without opening a disk when no pipe was waiting. Blood tests cover arguments, headers, records, limits, the worker and the wording.

### Live quick scan, 2027-01-01

Started by the user from the desktop app, with consent at the Windows prompt. The figures were read from the app window afterwards.

| Item | Result |
|---|---|
| Disk | Verbatim Vi550 S3 SATA SSD in a USB enclosure, 953.87 GiB |
| Blocks | 4,096 of 4,096 read, 4.00 GiB |
| Unreadable or unanswered | None |
| Slowest block | 46 ms |
| Windows log | No disk errors between the start of the app (15:15:22) and the check after the scan (15:18:37) |
| Health reading through the same launcher | Worked in the same session |

The duration was not recorded. The scan sampled about 0.4% of the disk, so it says little about the rest.

**This disk has a connection problem that the scan did not show.** Windows logged paging errors on disk 1, this disk's number earlier the same day, at 15:14:40, before the app started. Earlier that day it logged lost writes on this volume. A clean scan does not rule out a fault in the cable, port or enclosure.

### Live full scan, 2027-01-01

Started by the user from the desktop app, and read from the app window afterwards, like the quick scan.

| Item | Result |
|---|---|
| Disk | SanDisk Cruzer Blade USB stick, 15,682,240,512 bytes (14.61 GiB) |
| Blocks | 14,956 of 14,956 read, which is the whole disk |
| Unreadable or unanswered | None |
| Slowest block | 231 ms. No square on the map was marked as over 0.5 s |
| Text shown | "Every block could be read." |
| Windows log | One controller error (event 11) for this disk, at 15:20:01. See below |

The scan ran between 15:18 and 16:26. Its exact start, end and duration were not recorded, so it is not known whether the controller error fell inside it.

That error probably comes from the other USB disk, not from the stick. Windows logged five such errors for the stick that day, and each came within about two seconds of the Verbatim enclosure dropping off USB. Both are connected to the same USB root hub. The enclosure dropped off again after the scan, 15 times between 16:26:39 and 16:26:56.

### Live stop, 2027-01-01

Started and stopped by the user from the desktop app, and read from the app window afterwards.

| Item | Result |
|---|---|
| Disk and mode | The same SanDisk stick, full scan |
| Blocks | 126 of 14,956 read, 126 MiB |
| Unreadable or unanswered | None |
| Time taken | 7 s |
| Slowest block | 193 ms |
| Text shown | "Stopped before the end. No read errors in the 126 blocks read." |
| Page afterwards | Map kept, unread squares still empty, both scan buttons offered again |
| Helper | No helper process was running at 17:01:20 |
| Windows log | No disk errors, and neither USB disk dropped off, between the start of the app (16:48:51) and that check |

How quickly the helper ended after Stop was pressed was not measured here. With a file in place of the disk it took 31 ms.

### Live quick scan of the Windows disk, 2027-01-01

Started by the user from the desktop app, and read from the app window afterwards.

| Item | Result |
|---|---|
| Disk | Phison M8512GV7ECS-E152, the internal NVMe SSD that Windows runs from, 476.94 GiB |
| Blocks | 4,096 of 4,096 read, 4.00 GiB |
| Unreadable or unanswered | None |
| Time taken | 3 s |
| Slowest block | 13 ms |
| Text shown | "No read errors in the 4096 blocks sampled. The rest of the disk was not read." |
| Helper | No helper process was running at 17:44:59 |
| Windows log | No disk errors between the start of the app (17:40:35) and that check |

The scan sampled about 0.8% of the disk. An earlier quick scan of this disk the same day was finished according to the user, but its figures were lost when another scan began, so it is not counted. Results are now kept for each disk.

### Live unplugging, 2027-01-01

The user started a full scan from the desktop app and pulled the disk out while it ran. The figures were read from the app window afterwards.

| Item | Result |
|---|---|
| Disk and mode | The same SanDisk stick, full scan |
| Blocks | 310 of 14,956 read, 310 MiB |
| Unreadable or unanswered | None. The interrupted read was not counted as damage |
| Time taken | 22 s |
| Slowest block | 233 ms |
| Text shown | "The disk was disconnected during the scan. No read errors before that." |
| Timing | Windows logged the removal at 17:56:10.8. By the page's own clock the scan ended at about 17:56:11 |
| Page afterwards | The Storage page showed the card for a disconnected disk |
| Helper | No helper process was running at 17:56:38 |
| Windows log | No disk errors between the start of the app (17:55:02) and that check |

The card was above the visible part of the page, because the page kept its scroll position when the disk's own page closed. This was corrected afterwards and checked with a simulated unplugging.

### Live unplugging and reconnecting, 2027-01-01

Repeated by the user with the corrected app, this time with a quick scan of the same SanDisk stick.

| Item | Result |
|---|---|
| Blocks | 286 of 4,096 read, 286 MiB, none unreadable or unanswered |
| Time taken, slowest block | 17 s, 192 ms |
| Text shown | "The disk was disconnected during the scan. No read errors before that." |
| After unplugging | The card for a disconnected disk came into view by itself. Reported by the user |
| After reconnecting to the same port | The disk's page showed the result and the partial map again. Seen in the app window at 18:10:38 |
| Windows log | No disk errors between the start of the app (18:06:29) and that check |

This test showed a fault: while another disk was being scanned, the page of a disk with a kept result offered Stop, which would have stopped the other scan. Only the page of the disk being scanned offers it now.

### Live full scan of the Windows disk, 2027-01-01

Started by the user from the desktop app, and read from the app window afterwards.

| Item | Result |
|---|---|
| Disk | The same Phison NVMe SSD that Windows runs from |
| Blocks | 488,387 of 488,387 read, 476.94 GiB |
| Unreadable or unanswered | None |
| Time taken | 5 min 47 s, about 1.4 GiB each second |
| Slowest block | 44 ms |
| Text shown | "Every block could be read." |
| Helper | No helper process was running at 18:38:01 |
| Windows log | No disk errors between the start of the app (18:06:29) and that check |

**The scan outlasted the sleep time.** The laptop was on battery, set to turn off the screen and sleep after 3 minutes without input. The times below are from the Windows power log:

| Time | Event |
|---|---|
| About 18:27:21 | Scan started. Calculated from the time taken and the end below |
| 18:30:25 | No input for 3 minutes: screen off |
| 18:33:08 | Windows went to sleep, 163 s after the screen turned off |
| 18:37:32 | The user woke the computer |

In the 14 earlier standby periods that day, all on battery, Windows slept within 28 s of the screen turning off. The long wait fits the app's request holding until the scan ended at 18:33:08. That end time is a conclusion from the log; the app did not record it.

This test showed a fault: the page said the scan ended 26 s before the check, about 18:37:35, which is after the computer woke. The end was stamped when the window handled the result, and that waited until the computer woke. The time taken is measured by the scan itself and is not affected. The scan now records its own end time, before it lets the computer sleep. This was checked by tests, not by another live scan with the screen off.

## Not tested

- **A disk with real errors.** None was available. Unreadable and unanswered blocks were tested only with invented replies, and in the launcher harness with a file in place of a disk.
- **Sleep in the middle of a scan**, after closing the lid, choosing Sleep, or a scan on battery that runs more than 5 minutes past the sleep time.
- **The corrected end time** in a live scan that ends with the screen off.
