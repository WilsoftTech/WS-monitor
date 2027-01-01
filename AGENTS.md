# AGENTS.md — Wilsoft System Monitor

This is a Blood (`0.0.29`) native desktop application project developed by Wilsoft Labs.

## Quick Commands

- `blood check` — typecheck, ownership check, and effect verification
- `blood test` — run deterministic test suite
- `blood lint` — soundness, style, and dead-code lints
- `blood build --release -o wilsoft_monitor.exe` — build optimized native Windows executable
- `blood run` — build and run the desktop prototype (`wilsoft_monitor.main`)

## Reference Guides (Offline)

- `blood guide` — core language syntax, laws, and CLI workflow
- `blood guide std` — typed standard library signature card
- `blood guide ui` — `pkg/ui`, `pkg/ui/app`, and layout/style rules
- `blood guide ffi` — `extern service`, C ABI, and Windows linking rules
- `blood guide list` — full offline topic index

## Engineering Guardrails

- Keep Blood as the primary implementation language. Do not add Electron, React, Node.js, or Python runtimes.
- Keep data collection (`collectors/`), pure calculation (`engine.blood`), configuration (`config.blood`), and presentation (`ui/`) strictly separated.
- Wrap every telemetry metric in `Metric<T>`; never fabricate hardware readings or coerce unavailable values to zero.
- Distinguish `HostEnvironment.WindowsHost` from `HostEnvironment.WslGuest`.
- Run `blood check`, `blood test`, and `blood lint` after edits (all auto-sync disk).
- Do not fabricate benchmark or test results.
