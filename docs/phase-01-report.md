# Phase 01 Report — Wilsoft System Monitor

**Readiness Status:** `READY WITH CONDITIONS`

Phase 01 delivered a compiling, lint-clean, tested native Blood desktop application (`wilsoft_monitor.exe`) with real Win32 telemetry collection and a live GPU-accelerated native desktop window (`pkg/ui` + `pkg/ui/app` + Direct3D 12 / DirectComposition / DirectWrite). The readiness status is **READY WITH CONDITIONS** due to three specific, honestly measured items:

1. Idle GUI process memory (`146.80 MB` working set / `165.66 MB` private commit) exceeds the aspirational `< 50 MB` target due to the `d3d12.dll` / `dcomp.dll` / `DWrite.dll` native graphics runtime footprint (headless collector/engine RSS is `8.0 MiB`).
2. The executable uses the default console subsystem so `--probe`, `--bench`, and `--version` work directly in a terminal; a dedicated GUI-only build (`-Wl,/SUBSYSTEM:WINDOWS`) should be considered for release distribution.
3. No automated screenshot/visual inspection was executed inside this headless shell session; interactive visual QA of typography fallback (`Inter` / `JetBrains Mono`), high-DPI scaling, and live resizing is recommended before starting Phase 02.

---

## 1. Environment & Official Setup

- **Blood toolchain:** `blood 0.0.29 (#1d5852f2, store vintage #0a10e4f8)` (existing installation preserved, not upgraded or replaced).
- **Claude Code Blood skill:** Official skill files copied from `%LOCALAPPDATA%\Programs\Blood\share\blood\skill` to `~/.claude/skills/blood/` (verified version `0.0.29`).
- **Hardware / OS:** `LAPTOP-LBFIAV5H` — `Intel(R) Core(TM) Ultra 5 115U` (10 logical processors), `15.58 GiB` RAM, Windows 11 Pro 26H2 (`10.0.26300.0`, Build `26300.10251`), `x86_64`.
- **WSL:** Not installed. Native Windows development is fully supported and used directly.
- **Native dependencies:** Only official Blood packages (`ui`, `ui.app`, `motion`) locked in `package.lock` (11 verified dependencies). Zero Electron, React, Node.js, or Python runtimes.

See [blood-capability-matrix.md](blood-capability-matrix.md) for the full capability breakdown.

---

## 2. Project Structure & Deliverables

- Manifest & lockfile: `package.blood`, `package.lock`
- Core modules: `models.blood`, `config.blood`, `engine.blood`, `platform.blood`
- Collector: `collectors/win32.blood` (pure Blood `extern service Win32Api` binding `GetSystemTimes`, `GlobalMemoryStatusEx`, `GetTickCount64`, `GetNativeSystemInfo`, `GetComputerNameA`, `RegGetValueA`)
- Native UI: `ui/theme.blood`, `ui/view.blood`, `app.blood`, `main.blood`
- Tests: `engine_tests.blood`, `config_tests.blood`, `models_tests.blood`
- Benchmark: `bench/monitor_bench.blood`
- Documentation: `AGENTS.md`, `CLAUDE.md`, `README.md`, `DESIGN.md`, `ARCHITECTURE.md`, `SECURITY.md`, `ROADMAP.md`, `.env.example`, `.gitignore`, `docs/blood-capability-matrix.md`, `docs/phase-01-report.md`
- Compiled artifact: `wilsoft_monitor.exe` (`1,735,680` bytes / `1.66 MB`)

---

## 3. Commands Executed & Verification Results

| Command | Exit Code | Result |
|---|---|---|
| `blood pkg lock` | `0` | `pkg: 11 verified dependencies` (`ui`, `ui.app`, `motion`) |
| `blood check` | `0` | `ok: check` |
| `blood test` (clean initial run) | `0` | `ok listed=0 picked=20 executed=20 passed=20 failed=0 skipped=0 refused=0` (`16.23 s`) |
| `blood test` (post-lint cleanup) | `0` | `ok listed=0 picked=20 executed=1 passed=20 failed=0 skipped=0 refused=0 cached=19` (`8.18 s`) |
| `blood lint` (final) | `0` | `ok: 0 lint findings` |
| `blood build --release -o wilsoft_monitor.exe` (initial full build) | `0` | `ok: built wilsoft_monitor.main -> wilsoft_monitor.exe` (`27.13 s`) |
| `blood build --release -o wilsoft_monitor.exe` (incremental rebuild) | `0` | `ok: built wilsoft_monitor.main -> wilsoft_monitor.exe` (`5.78 s`) |
| `.\wilsoft_monitor.exe --version` | `0` | `Wilsoft System Monitor 0.1.0 (Blood 0.0.29)` |
| `.\wilsoft_monitor.exe --probe` | `0` | Live 2-sample Win32 telemetry output (`Status: LIVE`) |
| `.\wilsoft_monitor.exe --bench` | `0` | 1000-iteration Win32 collector + engine latency measurement |

### Test Coverage (20 deterministic tests)

- CPU utilization calculation with Win32 kernel-includes-idle semantics
- CPU counter reset detection
- CPU division-by-zero protection (`total_delta == 0`)
- Invalid CPU delta rejection (`kernel_delta < idle_delta`)
- Memory used/available/percentage calculation
- Memory zero-total division-by-zero protection
- Memory `available > total` anomaly rejection
- `parse_positive_u64` (valid, empty, zero, malformed)
- Windows 11 marketing name resolution (`Build >= 22000` correction over registry `"Windows 10 Pro"`)
- Monitoring engine lifecycle (`Initializing` -> `Active` -> `Error`)
- Utilization threshold classification (`Nominal`, `Elevated`, `Critical`, `Unavailable`)
- Fixed-capacity history ring buffer eviction
- Config defaults, normalization clamping, and `WSM_*` env parsing (missing, empty, malformed, overflow)
- `StaticProbe` service layer substitution (`HostEnvironment.WslGuest`)
- Byte unit formatting (`B`, `KiB`, `MiB`, `GiB`), uptime formatting, percentage rounding, status/env labels, `FILETIME` and architecture decoding

### Live Telemetry Sample (`.\wilsoft_monitor.exe --probe`, final binary)

```text
Wilsoft System Monitor — Live Probe
Environment: Windows Host (Native Win32)
OS: Windows 11 Pro 26H2 (Build 26300.10251)
Architecture: x86_64
Hostname: LAPTOP-LBFIAV5H
CPU Model: Intel(R) Core(TM) Ultra 5 115U
Logical Processors: 10
Status: LIVE
CPU Utilization: 8.6% (user 3.3%, kernel 5.2%, idle 91.4%)
Memory Utilization: 68.4% — 10.66 GiB / 15.58 GiB (avail 4.92 GiB)
System Uptime: 12d 00:04:03
Collector Latency: 127 us
Process RSS: 8.0 MiB
Samples: 2
```

---

## 4. Performance Benchmarks

**Methodology:**
- Cold CLI startup measured across 5 invocations of `.\wilsoft_monitor.exe --version` via PowerShell `Stopwatch`.
- Collection and ingestion latency measured internally over 1000 iterations using `std.perf.now_ns()` via `.\wilsoft_monitor.exe --bench`.
- Live GUI idle memory and CPU measured by launching `wilsoft_monitor.exe`, waiting 3 seconds for window initialization, confirming `MainWindowTitle == "Wilsoft System Monitor"`, then sampling `WorkingSet64`, `PrivateMemorySize64`, and `TotalProcessorTime` across a 3-second idle interval.

| Metric | Target | Measured (Actual) | Status |
|---|---|---|---|
| Executable size | Lightweight native | `1.66 MB` (`1,735,680` bytes) | Pass |
| Cold startup (`--version`, 5 runs) | `< 1000 ms` | `29.49, 16.63, 17.35, 16.16, 16.24 ms` (median `16.63 ms`) | Pass |
| Headless collector/engine RSS | `< 50 MB` | `8.0 MiB` (Peak `8.0 MiB`) | Pass |
| GUI window idle working set | `< 50 MB` | `146.77 – 146.80 MB` (`Private: 165.66 – 165.69 MB`) | Above target |
| GUI window idle CPU (3s window) | `< 1%` | `0.052%` system-wide (`0.521%` of 1 core; `0.0156 s` delta) | Pass |
| Avg sample + ingest latency (1000 iters) | Minimal | `44.08 us` (`min 20.20 us`, `max 174.80 us`) | Pass |
| Avg OS collector latency (1000 iters) | Minimal | `43.59 us` | Pass |
| Metric refresh interval | `1000 ms` | `1000 ms` (`ui.app.Shell.every`) | Pass |
| Full release build duration | — | `27.13 s` initial / `5.78 s` incremental | Recorded |
| Test execution duration | — | `16.23 s` initial / `8.18 s` cached | Recorded |

---

## 5. Limitations & Unresolved Issues

1. **GUI Working Set Footprint:** Native Direct3D 12 + DirectComposition + DirectWrite rendering pushes the GUI window RSS to ~147 MB on Windows 11, above the 50 MB stretch target. Investigate `pkg/ui` surface/atlas memory tuning or optional leaner rendering profiles in Phase 02.
2. **Console Subsystem on Release Binary:** Because `wilsoft_monitor.exe` is built with the default console subsystem (allowing `--probe`/`--bench`/`--version` stdout), launching it directly opens an attached console window alongside the native GUI window. Phase 02 should evaluate emitting both a CLI probe target and a `-Wl,/SUBSYSTEM:WINDOWS` desktop executable.
3. **Interactive Visual Verification:** While the native window (`HWND 591374`, title `Wilsoft System Monitor`) opened and remained responsive at 0.052% idle CPU, no automated UI screenshot capture was run in this environment. Manual visual inspection of layout, font loading (`Inter` / `JetBrains Mono` vs `Segoe UI` / `Consolas`), and resize behavior is recommended.
4. **Progress Bar Width:** `draw_progress_bar` uses a fixed `340.0 pt` track width in Phase 01; making it dynamically match container width across window resizes is a quick Phase 02 UI polish item.
5. **WSL Verification:** WSL is not installed locally; `HostEnvironment.WslGuest` is verified via `StaticProbe` unit tests rather than a live WSL guest run.
6. **Official Brand Logo:** No Wilsoft Labs logo asset was supplied, so only clean typographic branding is rendered.

---

## 6. Recommended Phase 02 Tasks (Awaiting Approval)

1. Conduct interactive visual QA of `wilsoft_monitor.exe` and make card progress bars dynamically sized (`w: .Fill`).
2. Add live scrolling sparkline charts using `engine.cpu_history` / `engine.mem_history` and `v.canvas`.
3. Split release targets into a `SUBSYSTEM:WINDOWS` desktop binary and a CLI diagnostic binary (or add `--silent`).
4. Profile `pkg/ui` D3D12 allocations to determine how much of the 147 MB RSS is configurable.
5. Implement per-core CPU metrics, disk capacity/I/O, network interface throughput, and a read-only process table.
6. Integrate the official Wilsoft Labs logo asset once supplied.

---

*Phase 01 complete. Halting before Phase 02 pending explicit user approval.*
