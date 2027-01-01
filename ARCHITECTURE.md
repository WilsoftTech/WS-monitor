# Architecture — Wilsoft System Monitor

## Architectural Principles

1. **Blood Primary Stack:** Application logic, telemetry models, calculations, tests, and the native desktop UI are implemented in Blood. One C file copies Windows structures that Blood cannot declare safely.
2. **Strict Layer Separation:** Raw OS collection, metric math, configuration, and UI presentation live in separate modules with explicit boundaries.
3. **Explicit Effects & Capability Discipline:** OS access is expressed through Blood's `SystemProbe` and `TelemetryProbe` services. Deterministic tests substitute fake probes without touching host hardware.
4. **Honest Telemetry:** Every reading is wrapped in `Metric<T>` (`.Available` or `.Unavailable { reason }`). Missing or invalid OS readings are never fabricated or silently coerced to zero.
5. **Host Environment Clarity:** `HostEnvironment` explicitly distinguishes `WindowsHost` (native Win32) from `WslGuest`, `LinuxHost`, `MacOsHost`, and `Unknown`.

## Module Map

| File | Responsibility |
|---|---|
| `workspace.blood`, `package.blood`, `gui/package.blood` | Workspace, capabilities, FFI symbols and linker settings |
| `main.blood` | Command-line program |
| `gui/main.blood` | Desktop program |
| `models.blood` | `Metric<T>`, host and snapshot types, formatters |
| `config.blood` | Defaults, validation and `WSM_*` variables |
| `settings.blood` | Saved user preferences |
| `engine.blood` | Overall CPU and memory math, health levels |
| `telemetry.blood` | Per-core, disk, network and process math; history with gaps; collector health; sampling schedule |
| `platform.blood` | `SystemProbe` service and `StaticProbe` test layer |
| `collectors/win32.blood` | Phase 01 collector (direct Blood FFI) |
| `collectors/native.blood`, `collectors/win32_native.c` | Phase 02 collectors and the C bridge |
| `sampler.blood` | Background sampling task |
| `storage_worker.blood` | Background device discovery and storage page state |
| `app.blood` | Application state, messages and window loop |
| `navigation.blood` | Page list |
| `ui/theme.blood`, `ui/components.blood`, `ui/charts.blood` | Palettes, reusable components, charts |
| `ui/view.blood`, `ui/pages.blood`, `ui/storage_pages.blood` | Window shell and one function per page |
| `report.blood`, `live_check.blood`, `bench/` | Diagnostics and benchmarks |
| `elevation.blood`, `elevation_native.c`, `storage/helper/` | Elevated, on-request reading of SATA health |
| `ui/scrollbar.blood` | Scroll bar shared by every page. The window loop in `app.blood` keeps it in step |
| `scan_worker.blood`, `ui/scan_card.blood` | Surface scan through the elevated helper, on its own task |
| `storage/`, `storage/probe/` | Storage diagnostics library and probe; see `docs/storage-architecture.md`. Used by the desktop program |

## Data Flow

```text
Windows APIs
    │
collectors/            raw counters
    │
sampler.blood          one background task, separate schedules
    │  bounded queue (16 batches, never blocks)
app.blood              drains the queue on a timer (UI thread)
    │
engine + telemetry     rates, percentages, history
    │
ui/                    reads state only
```

| Data | Interval |
|---|---|
| CPU, memory, disk, network | 1 s (0.5 to 5 s in Settings) |
| Processes | 2 s (2 to 10 s in Settings) |
| Drives | 10 s |
| Physical disks, partitions and USB ports | At startup, when devices change, and on Refresh |
| NVMe health | With each device check, and every 60 s while the Storage page is open |
| Host, processor and GPU details | At startup, once more after about 10 s, and on Refresh |

Memory is bounded: history has a fixed capacity, the queue holds 16 batches, and a batch that does not fit is dropped and counted.

## Decisions

| Decision | Reason | Cost |
|---|---|---|
| Collect on a background task | The first PDH read took up to 1 s and would freeze the window | The app must hand data between threads |
| One C file for Windows structures | Blood cannot safely declare unions, bit fields or COM tables | C code to audit; see `docs/ffi-security-audit.md` |
| C returns raw counters, Blood does the math | Calculations can be tested without Windows | More fields cross the boundary |
| PDH for cores and disks | Documented, works for all processor groups, needs no elevation | Slow first read |
| Two packages in a workspace | The console setting is a linker flag for the whole package | Two build commands |
| Settings in a small JSON file | A database is unnecessary for six values | None |
| Charts draw at most 120 points per line | Keeps drawing cost flat for any history length; each point is the highest value in its slot | Short dips can be hidden in long windows |

## CPU Utilization Calculation

On Windows, `GetSystemTimes` returns cumulative 100-nanosecond counters where `kernel_ticks` **includes** `idle_ticks`:

- `idle_delta = curr.idle - prev.idle`
- `kernel_non_idle_delta = (curr.kernel - prev.kernel) - idle_delta`
- `user_delta = curr.user - prev.user`
- `total_delta = (curr.kernel - prev.kernel) + user_delta`
- `total_pct = ((kernel_non_idle_delta + user_delta) / total_delta) * 100.0`

The first sample reports `Unavailable { reason: .NotYetSampled }`. Counter resets (`curr < prev`), overflow risks, invalid `kernel_delta < idle_delta`, and `total_delta == 0` all fail safely to `Unavailable` with a specific reason.

## Per-Processor Calculation

Per-processor figures come from PDH raw counters. Utilization is 100% minus idle time. If idle, user and kernel time differ from the interval by more than 5 points, user + kernel time is used instead, because Windows does not advance the idle counter of a parked core.

Every rate divides by measured elapsed time, not the nominal interval. A counter that goes backwards gives `CounterReset`, not a spike. Missed samples, including computer sleep, appear as gaps in the charts.
