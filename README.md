# Wilsoft System Monitor

A lightweight, native desktop system monitor developed by **Wilsoft Labs**, built in [Blood](https://github.com/anomalyco/blood) (`0.0.29`).

## What it shows

- **CPU:** total, per logical processor, user and kernel time, average effective clock
- **Memory:** physical use, commit charge, page file, kernel pools
- **Storage:** physical disks, NVMe and SATA health, partitions, USB link speed, drive capacity, throughput, and disks being connected or removed
- **Network:** adapter status, link speed, download and upload throughput
- **Processes:** a read-only table with search, sorting and top users
- **GPU:** adapter details and this app's own GPU memory (GPU load is not supported)

Readings that Windows does not provide are marked unavailable, never shown as zero. The app needs no administrator rights, changes nothing outside its own settings file, and makes no network connections.

## Build

Requires Blood 0.0.29 and its Windows toolchain (Clang, MSVC Build Tools, Windows SDK).

```powershell
blood check
blood test
blood lint
blood build wilsoft_monitor_gui.main -o build/wilsoft_monitor.exe
blood build wilsoft_monitor.main -o build/wilsoft_monitor_cli.exe
```

## Run

| Command | Purpose |
|---|---|
| `build\wilsoft_monitor.exe` | Desktop app, with no console window |
| `wilsoft_monitor.exe --page processes` | Open on a chosen page |
| `wilsoft_monitor_cli.exe --probe` | Two live CPU, memory and uptime samples |
| `wilsoft_monitor_cli.exe --report` | Output from every collector |
| `wilsoft_monitor_cli.exe --check` | Live checks of every collector on this computer |
| `wilsoft_monitor_cli.exe --bench` | Core collection latency |
| `wilsoft_monitor_cli.exe --collectors` | Latency percentiles and handle use |
| `wilsoft_monitor_cli.exe --version` | Version |

There are two programs because Windows fixes at link time whether a program has a console. The desktop app therefore cannot print to a terminal.

## Configuration

Use the Settings page for theme, motion, refresh intervals, chart history and startup page. Choices are saved in `%APPDATA%\Wilsoft\System Monitor\settings.json`.

Optional `WSM_*` environment variables set alert thresholds and override the saved interval and history. See [.env.example](.env.example).

## Documentation

- [AGENTS.md](AGENTS.md) — Agent workflow and engineering rules
- [CLAUDE.md](CLAUDE.md) — Claude Code setup and Blood skill notes
- [DESIGN.md](DESIGN.md) — Visual design system tokens
- [ARCHITECTURE.md](ARCHITECTURE.md) — Module map and telemetry pipeline
- [SECURITY.md](SECURITY.md) — Capability boundaries and privilege model
- [ROADMAP.md](ROADMAP.md) — Phased implementation plan
- [docs/phase-01-report.md](docs/phase-01-report.md) — Phase 01 engineering report
- [docs/blood-capability-matrix.md](docs/blood-capability-matrix.md) — Blood 0.0.29 Windows capability verification
- [docs/phase-02-report.md](docs/phase-02-report.md) — Phase 02 engineering report
- [docs/windows-api-matrix.md](docs/windows-api-matrix.md) — Windows APIs, definitions and unsupported metrics
- [docs/ui-visual-qa.md](docs/ui-visual-qa.md) — Visual checks and screenshots
- [docs/performance-profile.md](docs/performance-profile.md) — Memory, CPU and latency measurements
- [docs/benchmark-comparison.md](docs/benchmark-comparison.md) — Phase 01 against Phase 02
- [docs/ffi-security-audit.md](docs/ffi-security-audit.md) — Review of the native bridge
