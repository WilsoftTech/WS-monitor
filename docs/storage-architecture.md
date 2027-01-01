# Storage Architecture

## Structure today

```text
Windows storage drivers
    │  18 fixed queries through handles with no read or write access,
    │  plus volume names, USB location and a device event counter
storage/storage_native.c     opens, asks, returns raw bytes and the error code
    │
storage/device.blood         StorageDevice service, linear DeviceHandle
    │  raw bytes
storage/descriptor.blood     identity, capacity, sectors, partitions, extents, temperature
storage/nvme.blood           health log, Identify Controller, Identify Namespace
storage/nvme_errors.blood    error log entries, grouped by cause
storage/ata.blood            S.M.A.R.T. data and thresholds, IDENTIFY DEVICE
storage/usb.blood            device descriptor, port, link speed
storage/capability.blood     bus type, support status
storage/bytes.blood          bounds-checked readers used by every parser
    │
storage/query.blood          one outcome type: reading, refusal or bad reply
storage/discovery.blood      joins disks, partitions, volumes and USB ports
storage/health.blood         health verdict and repeated NVMe readings
storage/condition.blood      health percentage, after the method Hard Disk Sentinel publishes
storage/identity.blood       decides whether two sightings are the same disk
storage/changes.blood        change history and event debounce
    │
storage_worker.blood         the desktop program's background task and page state
ui/storage_pages.blood       storage page and disk details

storage/smart.blood          checks the helper's reply, judges ATA health
storage/scan.blood           surface scan plan, map and result; checks the helper's records
elevation.blood, elevation_native.c   start the helper with consent and receive one reply

scan_worker.blood            runs a surface scan on its own task
ui/scan_card.blood           scan card and map

storage/helper/              separate program, the only code that runs as administrator
storage/probe/               read-only command-line probe
```

`storage/` is its own package, `wilsoft_storage`, with no host capabilities. The desktop program uses it since Phase S02. The command-line program does not.

## Decisions

| Decision | Reason | Cost |
|---|---|---|
| Separate package | Its capability list is empty, which the compiler enforces. It builds and tests alone | One more manifest |
| One folder level, not the 13 folders in the brief | Blood names definitions by namespace, not by folder. Empty modules are unwanted | Later phases add files as they need them |
| C bridge, although direct Blood calls work | The query list is fixed in compiled code, the error code is captured at once, and offsets are checked against the SDK headers | About 350 lines of C to audit |
| C returns bytes, Blood parses | Parsing is where hostile or broken data does harm, and Blood checks every access | Offsets appear in both files |
| Open with zero access | Windows itself then blocks data reads and writes | Exact length, ATA S.M.A.R.T. and scanning need another path |
| Identify devices by interface path, never by drive letter | Letters move between devices | Paths also change with the port for devices without a serial number |
| Health log asked of the adapter | It describes the controller, so several namespaces do not duplicate it | None |
| 128-bit counters kept whole | Converting early could overflow silently | Callers must handle "does not fit" |
| A bad reply gives no reading | A partly parsed health log is worse than none | A device with one wrong field shows nothing for that query |
| The notification callback only counts | Nothing crosses from a Windows thread into Blood. Everything is read again, so no event detail can be missed | One full pass per change |
| Health is re-read only on the Storage page, and only from NVMe disks | A sleeping mechanical disk is never woken | The reading can be old until the page is opened |
| Discovery has its own task | A stuck disk must not stop the CPU and memory readings | One more thread |

## Planned additions

| Phase | Addition |
|---|---|
| Open from S03 | Test directly connected SATA disks without elevation |
| S05 | Test-file engine, behind a separate write service |
| S06 | Benchmark engine, sharing S05's file safety |
| S07 | History, alerts, filesystem checks, reports |

Long tasks will follow the existing `sampler.blood` pattern: one background task, a bounded queue and a stop flag. One lock per physical disk will prevent two intensive tests on the same device.

## Identity rules

1. Combine bus, model, serial number and capacity.
2. A missing, blank or repeated serial number is not an identity. Keep those devices apart by interface path, and say that their history may be incomplete.
3. Check the identity again after every reconnection and before every write phase.
4. Never merge two histories automatically when the evidence conflicts.
