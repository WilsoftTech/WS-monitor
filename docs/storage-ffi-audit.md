# Storage FFI Audit

Scope: `storage/storage_native.c` and `storage/device.blood`. Reviewed 2027-01-01 by the author of the code; an independent review is still advisable.

**Result: no open high or medium findings.** Four low-severity limits are listed below.

| Area | Finding | Evidence |
|---|---|---|
| Structure layout | Every NVMe, disk and USB offset that Blood parses is checked against the Windows SDK. ATA layouts have no SDK structure to check against | `_Static_assert` lines at the top of the bridge |
| Buffer bounds | Replies are limited to the caller's capacity and to 64 KiB | AddressSanitizer run with capacities 0, 1, 40, 64, 600 and 65,536 |
| Undefined behaviour | No reports | UndefinedBehaviorSanitizer, same run |
| Handle ownership | 77 handles before and after about 6,000 queries | Stress run |
| Handle cleanup on errors | Closed after success, disconnection and a malformed reply | `device_tests.blood` |
| System memory | Device lists are released on every path after creation | Code review |
| Pointer lifetime | No caller pointer is kept. All calls are synchronous | Code review |
| Integer overflow | Offsets, counts and sizes are checked before use | Tests with maximum values |
| Malformed replies | Every shorter form of the main replies is refused. Random replies never trap | `parser_tests.blood` |
| Error reporting | The Windows error is read immediately after the failing call | Code review |
| Unrestricted device control | Not reachable. Unknown operations are refused | Stress run used operations 0, 16 and 17 |
| Data access | Reading is denied on all six handles tested | Stress run |

## S02 additions

| Area | Finding | Evidence |
|---|---|---|
| Callback from a Windows thread | Only raises a counter. Reads no event data and calls no Blood code | Code review |
| Starting and stopping the watch | Guarded by a lock that the callback never takes, so unregistering cannot deadlock | Two threads for 15 s |
| Path and buffer sizes | Wrong sizes and missing terminators are refused | AddressSanitizer and UndefinedBehaviorSanitizer, 60,750 device paths |
| Handles | 77 before and after | Same run |

## S03 additions

| Area | Finding | Evidence |
|---|---|---|
| ATA S.M.A.R.T. operations 16 and 17 | The command is fixed in the bridge. The caller's argument is ignored | Code review |
| Buffer sizes and undefined behaviour | No reports | AddressSanitizer and UndefinedBehaviorSanitizer, 9,000 queries, capacities from 0 to 65,536 |
| Handles | 76 before and after | Same run |
| Successful reply | Not exercised on hardware: both disks refused. Parsing is tested with invented data | `parser_tests.blood` |
| NVMe error log, operation 18 | Log page fixed in the bridge. The caller chooses only the number of entries; anything outside 1 to 64 is refused. Entry offsets are checked against the SDK | `_Static_assert` lines. AddressSanitizer and UndefinedBehaviorSanitizer, 152,733 queries on three disks: no reports |
| Power state | Asks the Windows power manager. The bridge sends the device no request | Code review. Same run, 62,340 queries: no reports. 77 handles before and after |

## Low-severity limits

1. **Device replaced between listing and opening.** A device without a serial number has a path based on its port, so another one could take its place. Harmless for read-only queries. S02 reads each disk through one handle and repeats the pass if devices change. S05 must check identity before every write.
2. **No time limit.** Queries are synchronous, and a failing disk can hold one for many seconds. They must never run on the interface thread.
3. **Linear handles rely on one service.** `StorageDevice.query` accepts a plain number. Application code should use `open_device` and `DeviceHandle` only.
4. **Path length.** Paths over 511 characters are skipped. The gap shows in the reported total.
