# Security Policy — Wilsoft System Monitor

## Scope & Privilege Model

- **Zero Elevated Privileges:** Wilsoft System Monitor runs entirely as a standard unprivileged user process.
- **Read-Only Telemetry:** Phase 01 performs only read-only queries against documented Win32 APIs (`GetSystemTimes`, `GlobalMemoryStatusEx`, `GetTickCount64`, `GetNativeSystemInfo`, `GetComputerNameA`, `RegGetValueA`).
- **No Network Activity:** Phase 01 makes zero outbound network calls, opens no listening sockets, and collects or transmits no telemetry externally.
- **No Shell Execution:** System metrics are collected directly through native Win32 FFI calls rather than spawning PowerShell, CMD, or scripting runtimes.

## Blood Capability & FFI Boundaries

- Blood `caps` and `ffi` declarations in `package.blood` explicitly bound host access.
- `Win32Api` lists only the exact six Win32 symbols required for Phase 01 telemetry.
- Registry reads use `RegGetValueA` with explicit value-type flags (`RRF_RT_REG_SZ`, `RRF_RT_REG_DWORD`) and fixed-size bounded buffers (`512` bytes / `4` bytes), requiring no handle allocation.
- Environment configuration variables (`WSM_*`) are parsed strictly with numeric bounds clamping and safe fallbacks.

## Input & Counter Safety

- All counter subtractions check for counter reset (`curr < prev`) before subtracting.
- Overflow guards protect cumulative counter additions before computing ratios.
- Division-by-zero checks guard CPU `total_delta == 0` and memory `total_bytes == 0`.
- Non-UTF-8 or malformed OS strings fall back cleanly to explicit empty/unavailable labels rather than trapping.

## Known Pre-Alpha Considerations

Blood is pre-alpha (`0.0.29` on Windows experimental). Review `docs/blood-capability-matrix.md` and upstream Blood security advisories (`https://github.com/anomalyco/blood/blob/main/.github/SECURITY.md`) before production deployment.
