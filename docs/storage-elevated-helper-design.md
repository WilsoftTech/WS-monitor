# ATA Health and the Elevated Helper: Design

**Status: proposal. No code exists.** Written 2027-01-01 for Phase S03.

## Recommendation

Do not build the helper yet. First test two queries on a real SATA disk. Both are open to standard users, and together they may return everything the health page needs. Build the helper below only if that test fails on disks that matter.

An earlier document said that ATA S.M.A.R.T. needs administrator rights. That is true of the query tested then, but not of every query.

## Three routes to ATA health

| | A. Failure prediction | B. Extended S.M.A.R.T. read | C. Elevated helper |
|---|---|---|---|
| Windows call | `IOCTL_STORAGE_PREDICT_FAILURE` | `SMART_RCV_DRIVE_DATA_EX` | `SMART_RCV_DRIVE_DATA` |
| Administrator rights | No | No, by its definition | Yes |
| Drive's own pass or fail | Yes | Not in this design | Not in this design |
| Attributes | Yes | Expected | Yes |
| Thresholds | No | Expected | Yes |
| Windows version | All supported | Windows 11 and later headers | All supported |
| In the bridge today | Yes (operation 11) | No | No |

### Evidence

- **A.** The SDK defines it with no access requirement. Microsoft's sample disk driver fills the reply with the drive's 512-byte S.M.A.R.T. data. The smartmontools maintainer [describes smartctl using it](https://inbox.sourceware.org/cygwin/d5922237-d5ee-e82f-f35e-4fad284c7fb5@t-online.de/) for SATA disks without administrator rights.
- **B.** `winioctl.h` defines it with no access requirement. On this computer's NVMe disk, through a handle with access 0, it returned "not supported" (error 50). The older call returned "access denied" (error 5) on an identical handle, and an invented code returned error 1. So Windows knows the call and does not demand rights. No Microsoft documentation page was found for it.
- **Not proven:** neither has been tried on an ATA disk here.

### Two cautions for route A

- On SCSI-type disks, which can include USB disks, the sample driver first reads sector 0. That can wake a sleeping disk. Send the query only to disks Windows reports as SATA or ATA.
- Reading S.M.A.R.T. may wake an ATA disk as well. Read it when the user opens that disk's details or presses a button, never on a timer.

## Step 1: test on a SATA disk

1. Add one fixed operation to the bridge for route B, with two permitted subcommands: read data (D0h) and read thresholds (D1h).
2. Add both routes to `storage_probe --list`.
3. Compare the values with smartctl run as administrator.

| Result | Next step |
|---|---|
| B gives data and thresholds | Use B, with A where B is missing. No helper |
| Only A works | Use A. The drive's own pass or fail gives the verdict, and attributes are shown without limits. Decide whether thresholds justify the helper |
| Neither works | Build the helper |

## Step 2: the helper, if needed

### Shape

`wilsoft_storage_helper.exe` is a separate program in its own package. It reads one disk once, returns the reply and exits. There is no service, scheduled task or stored permission, so Windows asks for consent every time.

```text
desktop app (standard user)                 helper (administrator)
  1. user presses "Read S.M.A.R.T. data"
  2. creates a one-use named pipe
  3. starts the helper, Windows asks ─────►  4. checks its three arguments
                                             5. opens the disk, sends fixed reads
  7. checks who connected           ◄──────  6. writes one fixed-size reply, exits
  8. checks it is the same disk
  9. parses with the existing, tested code
```

### Interface

Arguments: protocol version, disk number, and the pipe's random 128-bit identifier in hexadecimal. Anything else ends the helper before it opens a device.

The reply has a fixed size: version, Windows error for each query, device descriptor, capacity, S.M.A.R.T. data and thresholds. The helper does not interpret drive data. All parsing stays in the unelevated app.

### Security decisions

| Risk | Decision |
|---|---|
| The required handle can also write to the disk | The helper's bridge contains only the fixed reads, has no write call, and closes the handle at once. This is enforced by review, **not by Windows**, unlike the zero-access path |
| Malware starts the helper itself | It gains one read of health data, after a consent prompt. No argument is a path, command or control code |
| Arguments redirect the output | The helper builds the pipe name from a fixed local prefix and the identifier, so it cannot be pointed at a file or another computer |
| Another program answers in the helper's place | The app accepts one local connection and checks that its process ID is the helper it started |
| A hostile pipe owner borrows the helper's rights | The helper connects at identification level, which does not allow acting as it |
| The disk number now means another disk | The reply includes the identity read through the same handle. The app discards it if the identity does not match |
| Serial number exposed | It is never in the arguments, which other programs can read |
| A failing disk never answers | The app stops waiting after 30 seconds and says so. A request stuck in a driver may keep the helper alive after that |
| The helper file is replaced before consent | Install under Program Files and sign it. **Both are release requirements** |

The last row matters today: builds are unsigned and sit in a folder the user can write to. Any program running as the user could swap the helper, or place a library beside it, and the prompt would show an unknown publisher. Checking a hash in the app would not close that gap. Until Phase 04 supplies an installer and signing, the helper should be used for development only.

### What the user sees

- A button on the disk's details page. Consent is never requested at startup or automatically.
- Text beside it: "Windows will ask for administrator permission. The disk is only read, and may spin up."
- Declining is a normal result: "Not read: permission was declined." It is never shown as a health problem.

### Blood constraints

- Blood's allowed Windows linker flags do not include an application manifest. The app must therefore request elevation when it starts the helper.
- Starting the helper and the pipe need about 150 lines of new C, in a bridge separate from `storage_native.c`. The storage library keeps its empty capability list.

### Tests

- Arguments: every missing, extra, oversized and non-hexadecimal form is refused.
- Replies: short, long, wrong version and random replies give no reading.
- Identity mismatch, wrong process, declined consent and timeout each give their own message.
- The helper's import table contains no write function.
- Live: one SATA disk compared with smartctl, and one NVMe disk refused cleanly.

## Rejected alternatives

| Alternative | Reason |
|---|---|
| Run the whole app as administrator | Puts the interface and all parsing of device data at full rights |
| Windows service | Permanent full-rights code for an occasional read |
| Scheduled task with stored rights | Removes the consent prompt for every program running as the user |
| ATA pass-through | Accepts any ATA command, including destructive ones. The S.M.A.R.T. calls are narrower |

## Decisions needed

1. Approve Step 1, which adds one read-only operation to the bridge.
2. Provide a SATA disk. A SATA disk in a USB enclosure does not answer the same question.
3. Permit installing smartctl for the comparison.
