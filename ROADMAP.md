# Roadmap — Wilsoft System Monitor

## Phase 01 — Engineering Foundation & Functional Prototype (Current)

- Verify installed Blood toolchain and configure official Blood coding skill for Claude Code.
- Establish modular Blood package structure and engineering documentation.
- Implement pure monitoring engine with explicit `Metric<T>` unavailability modeling.
- Implement native Win32 system collector (`kernel32.dll` / `advapi32.dll`).
- Verify `pkg/ui`, `pkg/ui/app`, and `pkg/motion` compatibility on Windows 11 x86-64.
- Deliver native desktop prototype displaying live 1 Hz telemetry.
- Implement deterministic unit tests and reproducible performance benchmarks.
- Publish `docs/phase-01-report.md` and `docs/blood-capability-matrix.md`.

## Phase 02 — Extended Telemetry & Live Visualizers (Requires Approval)

- Per-core CPU utilization breakdown and live scrolling sparkline charts.
- Disk I/O, volume capacity, and physical drive metadata collectors.
- Network interface throughput (RX/TX bytes/sec) and link status.
- Process table with sorting, filtering, and memory/CPU usage per process.
- Battery, thermal, and GPU adapters where exposed without elevated privileges.

## Phase 03 — Cross-Platform Parity & Alerting (Planned)

- Native Linux collector (`/proc/stat`, `/proc/meminfo`, `/proc/uptime`) and WSL guest detection.
- Native macOS collector (`host_processor_info`, `host_statistics64`, `sysctl`).
- Configurable threshold alerts and local diagnostics export (JSON/CSV).
- Custom Wilsoft Labs brand mark integration once official asset is supplied.

## Phase 04 — Packaging, Hardening & Distribution (Planned)

- Automated CI matrix across Windows, Linux, and macOS.
- Signed native release builds, installer packaging, and reproducible benchmark regression gates.
