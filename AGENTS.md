# AGENTS.md — Wilsoft System Monitor

This is a Blood (`0.0.29`) native desktop application project developed by Wilsoft Labs.

## Quick Commands

- `blood check` — typecheck, ownership check, and effect verification
- `blood test` — run deterministic test suite
- `blood lint` — soundness, style, and dead-code lints
- `blood build wilsoft_monitor_gui.main -o build/wilsoft_monitor.exe` — desktop app (no console)
- `blood build wilsoft_monitor.main -o build/wilsoft_monitor_cli.exe` — command-line diagnostics
- `build/wilsoft_monitor_cli.exe --check` — live checks against this computer (run after changing a collector)
- `blood build wilsoft_storage_probe.main -o build/storage_probe.exe` — read-only storage probe (`--list`, `--inventory`, `--health`, `--check`, `--watch SECONDS`)
- `blood build wilsoft_storage_helper.main -o build/wilsoft_storage_helper.exe` — elevated health helper; must sit beside the desktop app
- `scripts/capture_gui.ps1` — screenshots of the app's own window for visual checks
- `scripts/measure_gui.ps1` — startup, memory, CPU and long-session measurements

## Reference Guides (Offline)

- `blood guide` — core language syntax, laws, and CLI workflow
- `blood guide std` — typed standard library signature card
- `blood guide ui` — `pkg/ui`, `pkg/ui/app`, and layout/style rules
- `blood guide ffi` — `extern service`, C ABI, and Windows linking rules
- `blood guide list` — full offline topic index

## Engineering Guardrails

- Keep Blood as the primary implementation language. Do not add Electron, React, Node.js, or Python runtimes.
- Keep data collection (`collectors/`), pure calculation (`engine.blood`, `telemetry.blood`), configuration (`config.blood`), and presentation (`ui/`) strictly separated.
- Wrap every telemetry metric in `Metric<T>`; never fabricate hardware readings or coerce unavailable values to zero.
- Distinguish `HostEnvironment.WindowsHost` from `HostEnvironment.WslGuest`.
- The C bridge returns raw counters only. Put every rate, percentage and reset check in Blood, with a test.
- Never call a collector from the UI thread. Collection runs in `sampler.blood`.
- Storage code opens devices with access 0 and sends only `DeviceQuery` values or the bridge's other fixed read-only calls. Read `docs/storage-safety-model.md` before changing it.
- Only `storage/helper/` may run as administrator. Never add a command, path or option to it without reviewing `docs/storage-elevated-helper-design.md`.
- Monitoring stays read-only: no process termination, service changes or command-line collection.
- Run `blood check`, `blood test`, and `blood lint` after edits (all auto-sync disk).
- Do not fabricate benchmark or test results.
