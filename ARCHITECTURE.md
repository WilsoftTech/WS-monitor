# Architecture — Wilsoft System Monitor

## Architectural Principles

1. **Pure Blood Primary Stack:** Application logic, telemetry models, calculation engine, Win32 FFI bindings, tests, and native desktop UI are implemented in Blood.
2. **Strict Layer Separation:** Raw OS collection, metric math, configuration, and UI presentation live in separate modules with explicit boundaries.
3. **Explicit Effects & Capability Discipline:** OS access is expressed through Blood's `SystemProbe` service and `Win32Api` extern service. Deterministic tests substitute `StaticProbe` without touching host hardware.
4. **Honest Telemetry:** Every reading is wrapped in `Metric<T>` (`.Available` or `.Unavailable { reason }`). Missing or invalid OS readings are never fabricated or silently coerced to zero.
5. **Host Environment Clarity:** `HostEnvironment` explicitly distinguishes `WindowsHost` (native Win32) from `WslGuest`, `LinuxHost`, `MacOsHost`, and `Unknown`.

## Module Map

| File | Responsibility |
|---|---|
| `package.blood` | Package manifest, capabilities, FFI link declarations, UI dependencies |
| `models.blood` | Core telemetry data types (`Metric<T>`, `HostInfo`, `CpuCounters`, `SystemSnapshot`) and formatters |
| `config.blood` | Runtime configuration defaults, clamping/validation, and `WSM_*` environment parsing |
| `engine.blood` | Pure calculation engine (CPU delta, memory usage, health thresholds, history ring, OS name normalization) |
| `platform.blood` | `SystemProbe` service abstraction and deterministic `StaticProbe` test layer |
| `collectors/win32.blood` | Native Win32 collector (`GetSystemTimes`, `GlobalMemoryStatusEx`, `GetTickCount64`, `GetNativeSystemInfo`, `GetComputerNameA`, `RegGetValueA`) |
| `ui/theme.blood` | Design system tokens (colors, spacing, radii, typography constants) |
| `ui/view.blood` | Native `pkg/ui` declarative desktop interface (sidebar, overview cards, status pill, hardware panel) |
| `app.blood` | Desktop application lifecycle, state updates, 1 Hz timer loop, CLI diagnostic mode |
| `main.blood` | Executable entry point (`pub fn main() -> u8`) wiring `Win32Api`, `Win32Probe`, and `ui.WindowHost` |
| `*_tests.blood` | Deterministic unit and layer-substitution tests |
| `bench/monitor_bench.blood` | Microbenchmark entry for metric collection and engine ingestion latency |

## Data Flow

```text
Win32Api (kernel32.dll / advapi32.dll)
        │
        ▼
  collectors/win32.blood (Win32Probe layer for SystemProbe)
        │  RawSample + HostInfo
        ▼
  engine.blood (pure calculations + history ring)
        │  SystemSnapshot
        ▼
  ui/view.blood (pkg/ui native GPU/desktop surface)
```

## CPU Utilization Calculation

On Windows, `GetSystemTimes` returns cumulative 100-nanosecond counters where `kernel_ticks` **includes** `idle_ticks`:

- `idle_delta = curr.idle - prev.idle`
- `kernel_non_idle_delta = (curr.kernel - prev.kernel) - idle_delta`
- `user_delta = curr.user - prev.user`
- `total_delta = (curr.kernel - prev.kernel) + user_delta`
- `total_pct = ((kernel_non_idle_delta + user_delta) / total_delta) * 100.0`

The first sample reports `Unavailable { reason: .NotYetSampled }`. Counter resets (`curr < prev`), overflow risks, invalid `kernel_delta < idle_delta`, and `total_delta == 0` all fail safely to `Unavailable` with a specific reason.

## Phase 01 UI Strategy

Phase 01 targets Blood's official `ui` + `ui.app` native desktop packages with `motion` for transitions. Detailed verification results on Windows 11 x86-64 are documented in `docs/phase-01-report.md` and `docs/blood-capability-matrix.md`.
