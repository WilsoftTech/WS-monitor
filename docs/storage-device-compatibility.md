# Storage Device Compatibility

Only tested devices have results. "Not tested" makes no prediction.

## Tested

| | Internal NVMe SSD |
|---|---|
| Model, firmware | Phison M8512GV7ECS-E152, EHFMC0.0 |
| Connection | NVMe, Microsoft driver stack, standard user |
| Identity, capacity, sectors, partitions | Supported |
| Temperature | Supported, with warning (83 °C) and critical (85 °C) limits |
| NVMe health log, error log and Identify | Supported. The error log is empty |
| Failure prediction | Unsupported (error 1) |
| Surface scan as administrator | Quick scan works. Full scan not tested |
| Benchmark | Not tested |

Model, size, sector sizes, media type, bus and all four partitions matched the Windows `Get-PhysicalDisk` and `Get-Partition` output. Namespace size × sector size equals the Windows capacity exactly.

Health values matched smartctl 7.5; see `storage-health-methodology.md`.

| | USB flash drive |
|---|---|
| Model, firmware | SanDisk Cruzer Blade, 1.00 |
| Connection | USB 2.0, port 5 of the internal hub, 480 Mbit/s |
| Identity, capacity, sectors, partitions | Supported |
| Media type, failure prediction | Bridge restricted (error 1) |
| Temperature, NVMe health | Bridge restricted (error 87) |
| Surface scan as administrator | Full scan, Stop and unplugging during a scan work. A quick scan was started and interrupted on purpose, not finished |

A flash drive has no separate bridge. Here the status only means that the device does not answer the query.

| | SATA SSD in a USB enclosure |
|---|---|
| Model, firmware | Verbatim Vi550 S3, 0157 |
| Connection | USB Attached SCSI, Microsoft driver |
| Identity, capacity, sectors, partitions, media type | Supported |
| Temperature | Bridge restricted (error 1117) |
| Failure prediction, ATA S.M.A.R.T., NVMe health | Bridge restricted (error 1) |
| ATA S.M.A.R.T. as administrator | Supported through the elevated helper. Matches smartctl 7.5 |
| Surface scan as administrator | Quick scan works. Full scan not tested |

The firmware shown above (0157) comes from the enclosure. The drive itself reports H221215a. The app labels the first as given by the enclosure, and shows the second after S.M.A.R.T. data is read.

## Not tested

| Device | Expected difficulty |
|---|---|
| Directly connected SATA SSD, mechanical disk | S.M.A.R.T. may work without elevation. Sleeping disks must not be woken |
| USB hard disk, USB SSD, NVMe enclosure | Depends on the bridge |
| Other USB flash drives, SD card | Usually no health data |
| SAS, RAID, Storage Spaces | Controller may hide the disks |
| Virtual and network storage | Limited diagnostics |

## Status values

| Status | Meaning |
|---|---|
| Supported | The device answered and the reply was valid |
| Unsupported | The device or driver does not offer this |
| Permission denied | Windows requires more rights |
| Driver restricted | The request failed below Windows for another reason |
| Bridge restricted | A USB enclosure or its driver refused |
| Not tested | No attempt was made |
| Temporarily unavailable | Not ready, busy or disconnected |

The mapping from Windows errors to these values is in `storage/capability.blood`. It fits the one USB device tested so far.
