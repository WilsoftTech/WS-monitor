# Read-Only Surface Scan: Design

**Status: calculation core built and tested. The part that reads a disk is not built and needs approval.** Written 2027-01-01 for Phase S04. Code: `storage/scan.blood`.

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

Each read is unbuffered and can be cancelled. After 10 seconds without an answer it is cancelled and recorded as unanswered. A driver that ignores the cancellation can still hold the helper; the app then stops waiting and says so.

## Rules

1. A scan starts only when the user presses the button. It never starts by itself or repeats.
2. If the disk shows a health warning, the page recommends a backup first.
3. One scan at a time, and no S.M.A.R.T. reading during it.
4. A failed block is read once. Repeated attempts strain a failing disk.
5. The scan stops when the disk disappears, when Windows refuses a read for another reason, or when a record does not match.
6. It should also stop after many problems. The limit is open; see below.

## Wording

| Situation | Text says |
|---|---|
| Full scan, no errors | Every block could be read. Never "healthy" |
| Quick scan, no errors | No errors in the blocks sampled, and the rest was not read |
| Any unreadable or unanswered block | Problems found, with counts, and advice to back up |
| Stopped early | How far it got. Never a verdict on the disk |

Response times are shown, not judged: slow is not bad. A flash disk may answer quickly for blocks that hold no data, without reading its memory cells. Through USB, an error can come from the cable or enclosure, and the page must say so.

## Built so far

| Part | State |
|---|---|
| Block planning, for disks up to the Windows size limit | Done |
| Record parsing and checking against the plan | Done |
| Surface map of up to 512 squares, totals, percent | Done |
| Result and warning texts | Done |
| Helper scan mode, pipe reader in the app | Not built, needs approval |
| Scan card, map and Cancel button | Not built |
| Live test | Not done. Needs consent at the Windows prompt |

## Tests planned for the next step

- Helper arguments: every form other than the two exact ones is refused.
- Writing through the scan's handle is refused by Windows, tried on a disposable virtual disk, never on a real one.
- Cancel, app closed during a scan, helper killed, disk unplugged, and a read that never returns.
- Live: a quick scan of the USB stick, then of the SATA SSD.

## Decisions needed

1. **Approve the helper's scan mode** described above.
2. Stop after how many problem blocks? Recommended: 100, or 3 unanswered in a row.
3. May the Windows disk be scanned? Recommended: yes, because reading is safe, with a note that the computer may feel slow.
