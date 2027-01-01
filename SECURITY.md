# Security Policy — Wilsoft System Monitor

## Scope & Privilege Model

- **Zero Elevated Privileges:** Wilsoft System Monitor runs entirely as a standard unprivileged user process.
- **Read-Only Telemetry:** The app only queries documented Windows APIs, listed in `docs/windows-api-matrix.md`. It cannot end processes, change services or write the registry.
- **Least Process Access:** `PROCESS_QUERY_LIMITED_INFORMATION` is the only right requested. Command lines and environment variables are never read.
- **No Network Activity:** The app opens no connections and sends no data. Network figures come from adapter counters; packets are not captured.
- **One Local File:** Preferences are saved to `%APPDATA%\Wilsoft\System Monitor\settings.json`. No monitoring data is written to disk.
- **No Shell Execution:** System metrics are collected directly through native Win32 FFI calls rather than spawning PowerShell, CMD, or scripting runtimes.

## Blood Capability & FFI Boundaries

- Blood `caps` and `ffi` declarations in `package.blood` explicitly bound host access.
- `Win32Api` declares six Win32 functions. `NativeApi` declares the C bridge in `collectors/win32_native.c`, audited in `docs/ffi-security-audit.md`.
- Registry reads use `RegGetValueA` with explicit value-type flags (`RRF_RT_REG_SZ`, `RRF_RT_REG_DWORD`) and fixed-size bounded buffers (`512` bytes / `4` bytes), requiring no handle allocation.
- Environment configuration variables (`WSM_*`) are parsed strictly with numeric bounds clamping and safe fallbacks.

## Input & Counter Safety

- All counter subtractions check for counter reset (`curr < prev`) before subtracting.
- Overflow guards protect cumulative counter additions before computing ratios.
- Division-by-zero checks guard CPU `total_delta == 0` and memory `total_bytes == 0`.
- Non-UTF-8 or malformed OS strings fall back cleanly to explicit empty/unavailable labels rather than trapping.

## Known Pre-Alpha Considerations

Blood is pre-alpha (`0.0.29` on Windows experimental). Review `docs/blood-capability-matrix.md` and upstream Blood security advisories (`https://github.com/anomalyco/blood/blob/main/.github/SECURITY.md`) before production deployment.
