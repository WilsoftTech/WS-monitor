# Storage Safety Model

## Classes

| Class | Contents | Status |
|---|---|---|
| A. Read-only diagnostics | Identity, health, partitions, read-only scanning | Metadata queries implemented. Scanning is built (S04) and was tried on three real disks |
| B. File writes | Capacity verification, write benchmarks | Not implemented. Needs approval for each device |
| C. Destructive | Raw writes, format, partition changes, erase, firmware, forced dismount, repair | Prohibited. No code exists |

## How Class A is enforced

1. **Windows enforces it.** Every handle is opened with access 0. A stress test confirmed that reading data through such a handle is denied on every disk, volume and hub here.
2. **Fixed query list.** Blood sends a `DeviceQuery` value, and the bridge maps it to one of 18 built-in requests. No control code crosses the boundary, and unknown numbers are refused.
   Phase S02 added fixed operations outside that list: reading a volume's names, finding a disk's USB port, and counting device events. S03 added asking Windows whether a disk is powered. None takes a control code or changes a device. Reading names opens the volume's root through Windows, as Explorer does.
3. **No host capabilities.** The storage package declares none: no files, network, processes or environment.
4. **Replies are untrusted.** Every offset, length and count from a device is checked. Device text is reduced to printable ASCII. Volume labels may use any language, but control and direction-changing characters are replaced.
5. **Handles cannot leak by omission.** The compiler rejects code that does not close a device.

## Rules for later phases

**Surface scan (S04, see `storage-scan-design.md`)**
- Uses a separate read-only data handle in an elevated helper. The zero-access path stays as it is.
- Checks alignment, range and capacity before each read, with no addition that can overflow.
- Never starts by itself. Recommends a backup first if health warnings exist.
- Asks Windows not to sleep by itself while it runs. This changes no setting and ends with the scan.

**File writes (S05, S06)**
- A separate write service, so read-only code cannot reach it.
- The user confirms the device, the volume and the amount to be written. The identity is checked again before each write phase.
- Files go in an application-owned folder, created with "fail if it exists". Folders that redirect elsewhere are refused.
- Only files listed in the session's own manifest, and still matching it, are deleted.
- The Windows volume is excluded from full verification. A free-space reserve is always kept.

**Elevation** (built in S03 as `storage/helper/`; see `storage-elevated-helper-design.md`)
- The main application never runs elevated. A small helper performs only the approved diagnostic and then exits.
- The helper accepts fixed operations only, checks who is calling, and verifies the device itself.

## Wording

- The health rules are in `storage-health-methodology.md`.
- "Healthy" means that supported indicators show no warning. Missing indicators are listed.
- A refused query is shown as refused, never as healthy and never as a failure.
- On USB, a refusal describes the enclosure, not the disk inside.
- No failure dates. A failed capacity test is not automatically "counterfeit".

## Privacy

Serial numbers stay on the computer. The probe and the details page hide them unless asked. Device paths can contain them and are never shown. No report, test or document here contains one.
