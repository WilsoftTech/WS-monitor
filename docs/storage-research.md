# Storage Research

Phase S01, 2027-01-01. Evidence levels used below: **source** (repository or vendor page read for this phase), **secondary** (third-party description only), **general** (background knowledge, not checked in this phase).

## Reference applications

| Application | What it contributes | Evidence |
|---|---|---|
| Hard Disk Sentinel | Health shown with a text explanation. Its percentage multiplies weighted attribute penalties, and the weights are user-selectable | secondary, [vendor help](https://hdsentinel.com/help/en/52_cond.html) |
| CrystalDiskInfo | Compact health, temperature and attribute table. Many vendor-specific USB and RAID paths | source (file list only) |
| CrystalDiskMark | Small fixed set of named workloads; 5 passes and a 1 GiB file by default | secondary |
| DiskSpd | Separates software caching from write-through, and reports latency percentiles | [source](https://github.com/microsoft/diskspd) |
| smartmontools | ATA, SCSI and NVMe coverage. Uses a different pass-through type per USB bridge family | [source](https://www.smartmontools.org/wiki/USB) |
| F3 | Position-dependent patterns that detect wrapped addresses | [source](https://github.com/AltraMayor/f3) |
| H2testw | Fills free space with 1 GB files, then reads them back | secondary |
| USB Device Tree Viewer | Shows what the documented hub queries can provide. Based on Microsoft USBView | [source](https://www.uwe-sieber.de/usbtreeview_e.html) |
| GSmartControl | Graphical front end to smartctl | general |
| Victoria, HD Tune, HDDScan | Surface maps coloured by response time | general; no vendor documentation was found |
| Samsung Magician, WD Dashboard | Own-brand features. [Samsung](https://www.samsung.com/in/memory-storage/magician/) limits health and firmware features to its own drives | secondary |

## Feature comparison

"Planned" names the phase. Nothing is marked as available before it exists.

| Feature | Found in | Wilsoft |
|---|---|---|
| Device list and identity | All | S02. Queries proven in S01 |
| NVMe health | CrystalDiskInfo, smartmontools | S03. Proven in S01 without elevation |
| ATA S.M.A.R.T. | CrystalDiskInfo, smartmontools, Hard Disk Sentinel | S03. Needs elevation |
| USB bridge pass-through | CrystalDiskInfo, smartmontools | S03, standard SAT only |
| Read-only surface map | Victoria, HD Tune, Hard Disk Sentinel | S04. Needs elevation |
| Capacity verification | H2testw, F3 | S05, files only |
| Benchmark | CrystalDiskMark, DiskSpd | S06, files only |
| Erase, repair, firmware update | Several | Prohibited |

## Diagnostic methods worth adopting

- **Position in every block.** F3 stores the block's own offset in the block and derives the rest from it. Reading back a valid pattern with the wrong offset proves that addresses wrap, which ordinary corruption does not. It also salts the sequence so that a drive cannot infer it. Phase S05 will implement this idea independently.
- **Say how caching was handled.** DiskSpd controls Windows caching and write-through separately. Results are comparable only when both match.
- **Explain, do not score.** A single percentage hides which problem caused it and changes with the chosen weights. Wilsoft reports separate dimensions with their evidence. Since 2027-01-01 it also shows a percentage by request, next to the verdict and with its causes; see `storage-health-methodology.md`.
- **Slow is not bad.** A surface map shows response time. Only a failed read is an error.

## Specifications

| Specification | Used for | Note |
|---|---|---|
| NVM Express Base Specification (2.4 is current) | Health log, Identify | [nvmexpress.org](https://nvmexpress.org/specifications/). Offsets were taken from `nvme.h` in the Windows SDK |
| ATA Command Set (ACS) | IDENTIFY DEVICE, S.M.A.R.T. | Attribute meanings are vendor conventions, not part of the standard |
| SCSI/ATA Translation (SAT) | ATA commands through USB bridges | S03 |
| USB 2.0 and 3.x | Device descriptor, link speed | Structures from `usbspec.h` and `usbioctl.h` |

The ATA field positions come from general knowledge of the standard and were tested only with synthetic data. Check them against the published ACS text and a real disk before S03 ships.

## Windows documentation

- [Working with NVMe drives](https://learn.microsoft.com/en-us/windows/win32/fileio/working-with-nvme-devices): health data comes from `IOCTL_STORAGE_QUERY_PROPERTY`; the pass-through command is meant for vendor-specific commands only.
- [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew): an access of zero allows metadata queries; opening a disk for data needs administrator rights.
- [IOCTL_ATA_PASS_THROUGH](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddscsi/ni-ntddscsi-ioctl_ata_pass_through): needs read and write access to the device, and must be synchronous.
- [File buffering](https://learn.microsoft.com/en-us/windows/win32/fileio/file-buffering): unbuffered I/O has alignment requirements.
- [CM_Register_Notification](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_register_notification): device arrival and removal.

## Licences

| Project | Licence | Use |
|---|---|---|
| smartmontools | GPL-2.0 | Read for understanding only. Do not copy code or its drive and USB device database |
| F3 | GPL-3.0 | Read for understanding only |
| DiskSpd, CrystalDiskInfo, Blood | MIT | Reuse allowed with notice. None reused |
| Windows-driver-samples | MS-PL | Reuse allowed with conditions. None reused |
| CrystalDiskMark | No licence detected by GitHub | Treat as all rights reserved until checked |
| Hard Disk Sentinel, Victoria, HD Tune, HDDScan, H2testw, Magician, WD Dashboard | Proprietary | Ideas only |

No third-party code was copied. S.M.A.R.T. attribute names are common descriptive terms.

## Feasibility in Blood 0.0.29

| Need | Result |
|---|---|
| Call `CreateFileW` and `DeviceIoControl` directly from Blood | Works; verified with an isolated program |
| Parse raw replies in Blood | Works; all parsing is in Blood |
| Guarantee that devices are closed | Works; a `linear struct` makes forgetting to close a compile error |
| Replace devices in tests | Works, through the `StorageDevice` service |
| Device notifications | The Windows call works. Its callback arrives on a Windows thread, so the bridge must hand events to Blood |
| Cancellable unbuffered reads | The Windows calls work on an ordinary file |
| SQLite, CSV and PDF | Packages `bsqlite`, `sql.sqlite`, `csv` and `pdf` exist. `pdf` reads, splits and merges; creating reports with it is unproven |

## Limits found

- ATA S.M.A.R.T. and raw disk reads need administrator rights.
- No ATA disk, USB storage, SD card or RAID was available.
- USB bridges differ. smartmontools lists separate NVMe methods for ASMedia, JMicron and Realtek. These are vendor-specific commands and need separate approval.
