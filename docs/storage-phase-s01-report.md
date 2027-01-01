# Phase S01 Report — Wilsoft Storage Intelligence

**Readiness: READY WITH CONDITIONS**

Date: 2027-01-01. Branch `phase-02`, Blood 0.0.29 (unchanged).

## 1. Summary

Phase S02 can start. Windows lets a standard user read the identity, partitions, temperature and full NVMe health log of this computer's SSD, through handles that cannot read or write data. All 85 automated tests and all 12 live storage checks pass.

Conditions:

1. **Hardware.** Only one internal NVMe SSD was available. ATA and USB storage code is tested with synthetic data only.
2. **Elevation.** ATA S.M.A.R.T. and surface scanning need administrator rights. The helper-process design needs approval before S03.
3. **Comparison.** Health values have not been checked against another tool.
4. **Uncommitted work.** Phase 02 and this phase are both uncommitted. Commit Phase 02 first to keep them reviewable.

## 2. Repository baseline

The project has moved on since the Phase 01 figures in the brief: version 0.2.0, a C bridge, separate desktop and command-line programs, and 56 tests. All 56 passed with no lint findings before this work began.

## 3. What was added

| Item | Content |
|---|---|
| `storage/` | Package with device access, parsers, fixtures and tests |
| `storage/probe/` | `storage_probe.exe` with `--list` and `--check` |
| `workspace.blood` | Two new members |
| `docs/storage-*.md` | Research, architecture, API matrix, safety model, compatibility, FFI audit, this report |

No existing source file changed, and no dependency was added.

## 4. Research findings

- NVMe health needs no elevation here. Microsoft's documented query is enough, so no vendor command is needed.
- Partition layout also works without elevation, although its documentation says read access is required. Treat that as observed, not guaranteed.
- smartmontools and F3 are GPL. Nothing was copied, including device databases.

Details: [storage-research.md](storage-research.md), [storage-api-matrix.md](storage-api-matrix.md).

## 5. Blood FFI feasibility

Direct calls from Blood work. A small C bridge was still chosen, because it fixes the list of allowed queries in compiled code. All parsing is in Blood. Reasons and costs: [storage-architecture.md](storage-architecture.md).

## 6. Test results

| Check | Result |
|---|---|
| `blood check` | Pass |
| `blood test` | 85 passed, 0 failed (56 existing, 29 new) |
| `blood lint` | 0 findings |
| Desktop, command-line and probe builds | Pass |
| Repeat build of the probe | Identical files when the output name is the same |
| `storage_probe --check` | 12 passed, 0 failed |
| `wilsoft_monitor_cli --check` | 11 passed, 0 failed |
| Sanitizer stress of the C bridge | No reports, no handle growth |
| Full probe check, including discovery | 21 ms (target: under 2 s) |

Live checks compare independent sources. For example, the NVMe namespace size must equal the Windows capacity, and every volume must map to a known partition.

## 7. Security

Read-only is enforced by Windows, not only by this code: see [storage-safety-model.md](storage-safety-model.md) and [storage-ffi-audit.md](storage-ffi-audit.md). No write, scan or raw data read was performed on any disk. One 4 KiB read was made from an ordinary test program file to confirm unbuffered I/O.

## 8. Limits

- Not available: SATA SSD, mechanical disk, USB storage, SD card, RAID.
- Device arrival and removal were not tested with a real device.
- Detecting a sleeping disk is unsolved. The obvious Windows call gave a misleading answer for the system drive.
- The volume "dirty" flag was refused without elevation.
- The bridge error classification is provisional until USB storage is tested.

## 9. Left for later phases

`storage-health-methodology.md` (S03), `storage-benchmark-methodology.md` (S06) and `storage-testing-report.md` (S09) were not created, because there is nothing yet for them to describe.

## 10. Recommended S02 scope

1. Discovery model joining disks, partitions, volumes, drive letters and filesystems, including spanned volumes.
2. Device identity rules, with tests for duplicate serials, replacement and letter changes.
3. Arrival and removal events, tested with a real USB drive.
4. USB port to disk matching, and connection speed.
5. Storage overview and physical disk pages in the existing design.
6. Discovery on a background task, never on the interface thread.

## 11. Needed from the project owner

| Item | For |
|---|---|
| Approval to start S02 | S02 |
| A USB flash drive or USB disk to connect (read-only use) | S02 |
| Decision on a small elevated helper | S03 |
| A SATA disk, and permission to install a comparison tool such as smartctl | S03 |
