# Roadmap — Wilsoft System Monitor

## Phase 01 — Engineering Foundation & Functional Prototype (Complete)

- Verify installed Blood toolchain and configure official Blood coding skill for Claude Code.
- Establish modular Blood package structure and engineering documentation.
- Implement pure monitoring engine with explicit `Metric<T>` unavailability modeling.
- Implement native Win32 system collector (`kernel32.dll` / `advapi32.dll`).
- Verify `pkg/ui`, `pkg/ui/app`, and `pkg/motion` compatibility on Windows 11 x86-64.
- Deliver native desktop prototype displaying live 1 Hz telemetry.
- Implement deterministic unit tests and reproducible performance benchmarks.
- Publish `docs/phase-01-report.md` and `docs/blood-capability-matrix.md`.

## Phase 02 — Extended Telemetry & Live Visualizers (Complete, awaiting review)

- Per-core CPU, commit and page file, storage, network, and a read-only process table.
- Live charts, light and dark themes, saved settings, background sampling.
- Separate desktop and command-line programs.
- Not delivered: GPU load, battery and thermal readings. See `docs/phase-02-report.md`.

## Phase 03 — Cross-Platform Parity & Alerting (Requires Approval)

The Phase 02 report recommends validating GPU counters and deciding on text rendering memory first.

- Native Linux collector (`/proc/stat`, `/proc/meminfo`, `/proc/uptime`) and WSL guest detection.
- Native macOS collector (`host_processor_info`, `host_statistics64`, `sysctl`).
- Configurable threshold alerts and local diagnostics export (JSON/CSV).
- Custom Wilsoft Labs brand mark integration once official asset is supplied.

## Storage Intelligence (S01 to S03 closed, S04 in progress)

A separate track with phases S01 to S09. Each needs explicit approval. See `docs/storage-phase-s01-report.md` and `docs/storage-phase-s02-report.md`. Health rules are in `docs/storage-health-methodology.md`.

| Phase | Scope |
|---|---|
| S01 | Research, safety model, parsers, read-only probe |
| S02 | Discovery, device events, storage overview |
| S03 | Health diagnostics. Closed for development use. The elevated helper must be signed and installed before release; open items are in `docs/storage-phase-s03-report.md` |
| S04 | Read-only surface scan. Built. Live scans of three disks (two quick, two full) finished without unreadable blocks, and Stop and unplugging the disk worked in two more. One full scan on battery ran past the sleep time. The displayed end time of a scan that ends with the screen off is still to be corrected. No disk with real errors was available. See `docs/storage-scan-design.md` |
| S05 | Capacity and integrity verification |
| S06 | Performance benchmark |
| S07 | Filesystem checks, history, alerts, reports |
| S08 | Interface refinement |
| S09 | Security, performance and release audit |

## Phase 04 — Packaging, Hardening & Distribution (Planned)

- Automated CI matrix across Windows, Linux, and macOS.
- Signed native release builds, installer packaging, and reproducible benchmark regression gates.
