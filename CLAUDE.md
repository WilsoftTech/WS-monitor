# CLAUDE.md — Wilsoft System Monitor

See [AGENTS.md](AGENTS.md) for project commands and engineering guardrails.

## Claude Code Blood Skill

The official Blood (`0.0.29`) coding skill is installed at `~/.claude/skills/blood/` (copied directly from `%LOCALAPPDATA%\Programs\Blood\share\blood\skill`).

## Architecture Summary

- `package.blood` — manifest, capabilities, explicit Win32 FFI symbols (`kernel32`, `advapi32`), and official `ui`, `ui.app`, and `motion` packages.
- `models.blood` — telemetry types, `Metric<T>`, `HostEnvironment`, `SystemSnapshot`, formatters.
- `config.blood` — `MonitorConfig`, bounds normalization, `WSM_*` environment parsing.
- `engine.blood` — pure CPU delta math (handling Win32 kernel-includes-idle, counter resets, division by zero), memory usage math, health classification, history ring buffer.
- `platform.blood` — `SystemProbe` service interface + `StaticProbe` deterministic test layer.
- `collectors/win32.blood` — native Win32 collector via `extern service Win32Api`.
- `ui/theme.blood` — Wilsoft design system color, spacing, radius, and typography tokens.
- `ui/view.blood` — native `pkg/ui` desktop view hierarchy.
- `app.blood` — desktop app state, 1 Hz timer loop, message routing.
- `main.blood` — executable entry point.

## Important Blood Rules

- No `let mut`; use plain `let`.
- No `/* */` comments; use `//` or `///`.
- Exhaustive `match` without redundant `_ =>`.
- Use `.Some(x)` / `.None` / `.Available { value }` / `.Unavailable { reason }`.
- `test "..."` shares the `fn` namespace; keep test names distinct from functions.
- Pass `mut` / `move` explicitly at call sites (`f(mut x)`, `f(move x)`).
