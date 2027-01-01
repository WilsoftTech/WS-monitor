# Phase S04 Report — Read-Only Surface Scan

**Status: CLOSED for development use, with open items carried forward.** Not ready for release: the elevated helper is unsigned.

Date: 2027-01-01. Branch `main`, Blood 0.0.29 (unchanged).

## 1. Summary

The Storage page can read a disk from the first block to the last, or a sample of 4,096 blocks, and shows which blocks could not be read. It writes nothing and repairs nothing. Each scan needs administrator permission.

Scans of three real disks found no unreadable blocks. No disk with real errors was available, so the display of damage was tested with invented data only.

## 2. Scope delivered

| Item | Result |
|---|---|
| Quick and full scan, map, slowest block, time taken | Done |
| Stop, and unplugging during a scan | Done. Both tested live |
| Last result of each disk kept until the app closes, also for a disconnected disk | Done |
| Computer kept awake during a scan | Done. One live scan on battery ran past the sleep time |
| Health percentage beside the verdict | Done. Rules in `storage-health-methodology.md` |
| Scroll bar on every page | Done |

The design and every live result are in `storage-scan-design.md`.

## 3. Closing checks

| Check | Result |
|---|---|
| `blood check`, `blood lint` | Pass, 0 findings |
| `blood test` | 201 passed, 0 failed |
| `storage_probe --check` | 30 passed, 0 failed, 2 skipped (NVMe checks on the two USB disks) |
| `wilsoft_monitor_cli --check` | 11 passed, 0 failed |
| Builds | All four programs build |

Not repeated at closing: the live scans and the sanitizer runs of the scan launcher, which were done earlier in the phase.

## 4. Carried forward

| Item | Where it goes |
|---|---|
| Sign the helper and install it under Program Files | Phase 04. **Required before anyone else uses it** |
| Scan of a disk with real errors | When such a disk is available |
| Computer going to sleep in the middle of a scan | S09 |
| The corrected end time, in a live scan that ends with the screen off | S09 |
| Independent review of the C bridges, including the scan launcher | S09 |
