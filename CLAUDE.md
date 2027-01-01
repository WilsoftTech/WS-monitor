# CLAUDE.md — Wilsoft System Monitor

See [AGENTS.md](AGENTS.md) for project commands and engineering guardrails.

## Claude Code Blood Skill

The official Blood (`0.0.29`) coding skill is installed at `~/.claude/skills/blood/` (copied directly from `%LOCALAPPDATA%\Programs\Blood\share\blood\skill`).

## Architecture Summary

See [ARCHITECTURE.md](ARCHITECTURE.md) for the module map and data flow. In short: `collectors/` reads Windows, `sampler.blood` runs the collectors on one background task, `telemetry.blood` and `engine.blood` do the math, `app.blood` holds state, and `ui/` draws it. `gui/` is the desktop program and the root `main.blood` is the command-line one.

## Important Blood Rules

- No `let mut`; use plain `let`.
- No `/* */` comments; use `//` or `///`.
- Exhaustive `match` without redundant `_ =>`.
- Use `.Some(x)` / `.None` / `.Available { value }` / `.Unavailable { reason }`.
- `test "..."` shares the `fn` namespace; keep test names distinct from functions.
- Pass `mut` / `move` explicitly at call sites (`f(mut x)`, `f(move x)`).
