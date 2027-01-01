# FFI Security Audit

Scope: `collectors/win32_native.c` (the C bridge), `collectors/native.blood`, and `collectors/win32.blood`. Reviewed 2027-01-01.

**Result: no open high or medium findings.** Three low-severity limits are listed below.

## Why there is a C bridge

Phase 01 had no C code. `MIB_IF_ROW2`, `SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX`, PDH and DXGI use unions, bit fields, callbacks and COM tables that Blood's `extern service` cannot declare safely. The bridge compiles against the official SDK headers and copies results into flat structs. It returns raw counters; every rate, percentage and reset check is in tested Blood code.

## Checks

| Area | Finding | Evidence |
|---|---|---|
| Struct size and alignment | Match on both sides | 10 `_Static_assert` checks in C; a Blood test asserts the same sizes |
| Buffer bounds | The caller passes a capacity with every array; each loop stops at it | Code review |
| Pointer lifetime | C keeps no pointer to caller memory. Names are copied into fixed arrays | Code review |
| Strings | Truncated names become empty, never split UTF-8. Blood decodes up to the terminator | Unit test |
| Handles | Process, snapshot, interface table, PDH query and COM objects are released on every path | 235 handles before and after 1,220 collections; `--check` repeats this |
| Memory safety | No reports from AddressSanitizer or UndefinedBehaviorSanitizer | Live run of the bridge, exit 0 |
| Thread safety | PDH state is behind a lock. Everything else uses local state | Code review |
| Errors | Each call returns success or failure; failures become `Unavailable`, never zero | Unit tests |
| Integer safety | Counter resets are checked before subtraction; rates use floating point | Unit tests |

## Privileges and privacy

- `PROCESS_QUERY_LIMITED_INFORMATION` is the only process right requested.
- No command lines, environment variables, window titles, file contents or packets are read.
- There is no code to end processes, change services, write the registry or open sockets.
- The app writes one file: `%APPDATA%\Wilsoft\System Monitor\settings.json`. It holds six display preferences, is validated on load, and is replaced atomically.

## Low-severity limits

1. **PID race.** A process can exit and its PID be reused between the snapshot and `OpenProcess`, pairing an old name with new figures for one refresh. Creation time stops this from corrupting CPU rates.
2. **Fixed limits.** 256 logical processors and 4,096 processes. The process total is still counted past the limit; the processor limit is not reported.
3. **DLL search.** System libraries load through normal import tables. Signing and hardened load flags belong to the packaging phase.
