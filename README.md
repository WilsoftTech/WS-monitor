# Wilsoft System Monitor

A lightweight, native desktop system monitor developed by **Wilsoft Labs**, built in [Blood](https://github.com/anomalyco/blood) (`0.0.29`).

## Phase 01 Scope

- Native Win32 telemetry collector (`GetSystemTimes`, `GlobalMemoryStatusEx`, `GetTickCount64`, `GetNativeSystemInfo`, `GetComputerNameA`, `RegGetValueA`).
- Pure Blood monitoring engine with consecutive-counter CPU utilization, memory calculations, counter-reset detection, division-by-zero guards, and explicit `Metric<T>` unavailability modeling.
- Host environment separation (`WindowsHost` vs `WslGuest` vs other OS targets).
- Native desktop UI prototype powered by Blood's official `pkg/ui`, `pkg/ui/app`, and `pkg/motion`.
- Deterministic unit and service-layer tests.
- Reproducible CLI probe and latency benchmark modes.

## Build & Run

```powershell
# Typecheck and ownership check
blood check

# Run deterministic unit tests
blood test

# Run soundness and style lints
blood lint

# Build optimized native executable
blood build --release -o wilsoft_monitor.exe

# Launch native desktop window
.\wilsoft_monitor.exe

# Run live CLI telemetry probe (2 consecutive samples)
.\wilsoft_monitor.exe --probe

# Run collection & engine latency benchmark (1000 iterations)
.\wilsoft_monitor.exe --bench
```

## Configuration

See [.env.example](.env.example) for optional `WSM_*` environment variables controlling refresh interval, history buffer capacity, and warning/critical thresholds.

## Documentation

- [AGENTS.md](AGENTS.md) — Agent workflow and engineering rules
- [CLAUDE.md](CLAUDE.md) — Claude Code setup and Blood skill notes
- [DESIGN.md](DESIGN.md) — Visual design system tokens
- [ARCHITECTURE.md](ARCHITECTURE.md) — Module map and telemetry pipeline
- [SECURITY.md](SECURITY.md) — Capability boundaries and privilege model
- [ROADMAP.md](ROADMAP.md) — Phased implementation plan
- [docs/phase-01-report.md](docs/phase-01-report.md) — Phase 01 engineering report
- [docs/blood-capability-matrix.md](docs/blood-capability-matrix.md) — Blood 0.0.29 Windows capability verification
