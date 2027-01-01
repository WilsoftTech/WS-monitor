# Phase S03 Report — Health Diagnostics

**Status: CLOSED for development use, with open items carried forward.** Not ready for release: the elevated helper is unsigned.

Date: 2027-01-01. Branch `main`, Blood 0.0.29 (unchanged).

## 1. Summary

The Storage page judges the health of NVMe disks automatically, and of SATA disks in USB enclosures on request, with administrator permission. Every warning names the reading behind it. A disk that cannot be read is shown as not known, never as healthy.

Readings from one NVMe SSD and one SATA SSD matched smartctl 7.5. No failing disk, mechanical disk or directly connected SATA disk was available.

## 2. Scope delivered

| Item | Result |
|---|---|
| NVMe verdict, details and repeat reading every 60 s | Done |
| NVMe error log, grouped by cause | Done. Entries tested with invented data only |
| ATA S.M.A.R.T. through a USB enclosure | Done, through the elevated helper. One enclosure tested |
| ATA S.M.A.R.T. without elevation | Built into the probe. Refused by the USB enclosure, untested on a direct connection |
| Enclosure and drive firmware told apart | Done |
| Sleeping disks shown, without waking them | Done. Tested with one USB stick |

The rules are in `storage-health-methodology.md`, the helper in `storage-elevated-helper-design.md`.

## 3. Closing checks

| Check | Result |
|---|---|
| `blood check`, `blood lint` | Pass, 0 findings |
| `blood test` | 148 passed, 0 failed, before S04 code was added (107 at the end of S02) |
| `storage_probe --check` | 30 passed, 0 failed, 2 skipped (NVMe checks on the two USB disks) |
| `wilsoft_monitor_cli --check` | 11 passed, 0 failed |
| Sanitizer stress of the error log and power calls | No reports in 152,733 error-log queries and 62,340 power queries on three disks. Requests for 0 or more than 64 entries were always refused. 77 handles before and after |
| Builds | All four programs build |

Not repeated at closing: the elevated reading and the declined prompt, which were tested live earlier in the phase, and the memory and CPU measurements, last taken in S02.

## 4. Carried forward

| Item | Where it goes |
|---|---|
| Sign the helper and install it under Program Files | Phase 04. **Required before anyone else uses it** |
| Directly connected SATA disk: test both routes without elevation | When such a disk is available |
| A mechanical disk, and a disk that reports a fault | When available |
| Consent given with a second administrator's password | S09 |
| ATA field positions against the published ACS text. They agree with smartctl on one disk | S09 |
| Independent review of the C bridges | S09 |
