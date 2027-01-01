# Storage API Matrix

Tested on 2027-01-01 on Windows 11 Pro build 26300 as a **standard user**, on one internal NVMe SSD and, from S02, one USB stick. "Works" means the call returned data here. It is not a claim about other hardware.

## Used by the storage library

Device queries are sent through a handle opened with access 0. The last three rows do not use one.

| Query | Windows call | Result |
|---|---|---|
| Identity, bus | `IOCTL_STORAGE_QUERY_PROPERTY`, device property | Works |
| Rotating or solid state | Seek penalty property | Works |
| Sector sizes | Access alignment property | Works |
| Temperature and limits | Device temperature property | Works, about 6 ms |
| NVMe health log | Adapter protocol-specific property, log page 02h | Works, about 5 ms |
| NVMe error log | Adapter protocol-specific property, log page 01h, up to 64 entries | Works. The drive tested holds no errors |
| NVMe Identify Controller and Namespace | Protocol-specific property | Works, under 1 ms |
| Disk number | `IOCTL_STORAGE_GET_DEVICE_NUMBER` | Works |
| Capacity | `IOCTL_DISK_GET_DRIVE_GEOMETRY_EX` | Works. Replaces the length query, which is denied |
| Partitions | `IOCTL_DISK_GET_DRIVE_LAYOUT_EX` | Works, although Microsoft documents that read access is needed |
| Volume to disk mapping | `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` | Works |
| Failure prediction | `IOCTL_STORAGE_PREDICT_FAILURE` | Refused by this NVMe drive (error 1). Untested on ATA, where it should return S.M.A.R.T. data without elevation |
| ATA S.M.A.R.T. data and limits | `SMART_RCV_DRIVE_DATA_EX` | Not supported by this NVMe drive (error 50). Refused by a USB enclosure (error 1). Untested on a directly connected SATA disk |
| USB hub, port and link | `IOCTL_USB_GET_NODE_INFORMATION`, `..._CONNECTION_INFORMATION_EX` and `_EX_V2` | Works |
| Device list | `SetupDiGetClassDevsW`, `SetupDiEnumDeviceInterfaces`, `SetupDiGetDeviceInterfaceDetailW` | Works |
| Volume label, filesystem, mount paths | `GetVolumeNameForVolumeMountPointW`, `GetVolumePathNamesForVolumeNameW`, `GetVolumeInformationW` | Works, including volumes without a letter |
| USB port of a disk | `CM_Get_Parent`, `CM_Get_Device_Interface_ListW`, device address property | Works on a USB 2.0 stick |
| Powered or asleep | `GetDevicePowerState` | Works on a USB stick: reported off after Windows powered it down, and did not wake it. In S01 it wrongly reported the running NVMe drive as off. That did not recur in 279 readings, but the answer is not used for NVMe |
| Device events | `CM_Register_Notification` for disks and volumes | Works. Removal and arrival of a USB stick gave two events each |

## Tested, not used yet

| Call | Result | Phase |
|---|---|---|
| `IOCTL_STORAGE_GET_HOTPLUG_INFO`, write cache, trim, unique ID, adapter properties | Return data | Later |
| NVMe health log for namespace FFFFFFFFh through the device property | Refused (error 1117). Namespace 0 works | - |
| Endurance property | Refused (error 1117) | - |
| `IOCTL_DISK_IS_WRITABLE` | Works | Later |
| `FSCTL_GET_NTFS_VOLUME_DATA` | Works through the root folder, not through a zero-access volume handle | S07 |
| `FSCTL_IS_VOLUME_DIRTY` | Refused: error 1 on the volume, 87 on the root folder | S07, needs another method or elevation |
| Overlapped, unbuffered `ReadFile` | Works on a file. A misaligned length is refused (error 87) | S04 |
| `CancelIoEx` | Callable. Cancelling a real pending read is untested | S04 |

## Needs administrator rights

| Call | Evidence |
|---|---|
| Opening a disk or volume for reading | Denied (error 5) |
| `IOCTL_DISK_GET_LENGTH_INFO` | Denied (error 5) |
| `SMART_GET_VERSION` | Denied (error 5) |
| `IOCTL_SCSI_PASS_THROUGH` with fixed S.M.A.R.T. reads | Works as administrator through one USB enclosure. Not in the project |
| `IOCTL_ATA_PASS_THROUGH` and its direct form, `SMART_RCV_DRIVE_DATA` | Defined as needing read and write access. Not attempted |

## Deliberately not used

`IOCTL_STORAGE_PROTOCOL_COMMAND`, `IOCTL_SCSI_MINIPORT`, `SMART_SEND_DRIVE_COMMAND`, hub reset and port cycling. They can change device state or send vendor-specific commands.
