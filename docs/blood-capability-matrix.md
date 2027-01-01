# Blood 0.0.29 Windows Capability Matrix

Verified on **2027-01-01** against the installed Blood toolchain on Windows 11 x86-64.

## Environment Snapshot

| Property | Verified Value |
|---|---|
| Compiler | `blood 0.0.29 (#1d5852f2, store vintage #0a10e4f8)` |
| Install Root | `C:\Users\THIS PC\AppData\Local\Programs\Blood` |
| Install Archive | `blood-0.0.29-windows-x86_64.zip` (SHA-256 `d171ec135ccffc0ef69a218c25bcb349578775ad614adc26799cbc832d1388bb`) |
| Claude Code Skill | Configured at `~/.claude/skills/blood/` (version `0.0.29`) |
| Host OS | Windows 11 Pro 26H2 (`Microsoft Windows NT 10.0.26300.0`, Build `26300.10251`) |
| Architecture | `x86_64` (`X64`) |
| Hostname | `LAPTOP-LBFIAV5H` |
| CPU | `Intel(R) Core(TM) Ultra 5 115U` (10 logical processors) |
| Physical Memory | `15.58 GiB` |
| WSL Status | Not installed (`wsl --status` returned not installed) |
| Native C/LLVM Toolchain | Clang `23.1.7` (`x86_64-pc-windows-msvc`), `lld-link.exe` present |
| MSVC / Windows SDK | Visual Studio 18, Windows SDK `10.0.26100.0` |

## Capability Verification

| Capability | Status | Evidence / Notes |
|---|---|---|
| `blood check` | Supported | Passed (`ok: check`), typecheck + ownership + effect verification |
| `blood test` | Supported | Passed (`56/56` in Phase 02, deterministic incremental verdict caching) |
| `blood lint` | Supported | Passed (`ok: 0 lint findings`) |
| `blood build --release` | Supported | Built `1.66 MB` native PE x86-64 executable (`wilsoft_monitor.exe`) |
| `blood pkg search/show/lock` | Supported | Resolved & locked 11 verified dependencies (`ui`, `ui.app`, `motion`, transitive) |
| `blood guide` / offline docs | Supported | 19 offline guide topics plus `std.sig` and `pkg.sig` |
| `blood bench` / `blood profile` | Available in CLI | Listed in `blood --help`; Phase 01 latency benchmark executed natively via `--bench` |
| `blood toolchain install/default` | Limited on Windows | Upstream docs note downloads/`default` are not yet supported on Windows |
| `blood rewrite` | Limited on Windows | Upstream help notes `Linux/macOS` |
| Native Win32 FFI (`extern service`) | Supported | Verified for simple signatures. Unions, bit fields and COM need a C bridge |
| `std.perf.rss_bytes()` / `peak_rss_bytes()` | Supported | Returned live `8.0 MiB` RSS/peak RSS on Windows |
| `std.perf.now_ns()` | Supported | Used for collector and benchmark nanosecond timing |
| `pkg/ui` native desktop rendering | Supported | Linked against `d3d12.dll`, `dcomp.dll`, `dwmapi.dll`, `DWrite.dll`, `dxgi.dll`, `USER32.dll`, `GDI32.dll`, `IMM32.dll` |
| `pkg/ui/app` window & timer loop | Supported | Opened live window titled `Wilsoft System Monitor` with 1 Hz `Shell.every` timer |
| `pkg/motion` | Supported | Added and locked (`0.1.0`); used through the window motion preference |
| C sources in a package (`c_sources`, `c_flags`) | Supported | `collectors/win32_native.c` compiles as C23 and links on Windows |
| Workspace with two programs | Supported | `workspace.blood` builds a console and a windowed executable |
| `-Wl,/SUBSYSTEM:WINDOWS` | Supported, per package | PE subsystem 2 (windowed) and 3 (console) confirmed in the built files |
| Background tasks (`PoolTasks`, `Channel`) | Supported | Collectors run off the UI thread |
| `canvas_static` charts | Supported | Up to 256 strokes per canvas |
| ClearType text atlas | On by default, no documented setting | Costs about 48 MiB; the runtime reads `BLOOD_UI_CLEARTYPE` |
| WSL guest monitoring | Not testable locally | WSL is not installed on this development machine; `HostEnvironment.WslGuest` modeled and tested via `StaticProbe` |
| High-DPI / resizing | Supported by `pkg/ui` | Verified at 150% scaling; other levels pending. See `ui-visual-qa.md` |
| Official `ui` package maturity | Experimental (`0.x`) | Windows target is explicitly marked experimental in Blood `0.0.29` docs |
