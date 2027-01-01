# Phase 02 Report — Wilsoft System Monitor

**Readiness: READY WITH CONDITIONS**

Date: 2027-01-01. Version 0.2.0, branch `phase-02`, Blood 0.0.29 (unchanged).

## 1. Executive summary

The monitor now shows live CPU, memory, storage, network, process and GPU adapter data in a native desktop window, and a separate command-line program provides diagnostics. All 56 automated tests and all 11 live checks pass, with no lint findings.

Conditions to clear before release:

1. **Scaling:** the interface was checked at 150% only. 100%, 125% and 200% are pending.
2. **Memory:** the window uses about 140 MiB, above the 50 MB Phase 01 target. Almost all of it is the graphics runtime. Turning off ClearType would save 48 MiB, but the switch is undocumented, so it needs a decision.
3. **Human review:** a person has not yet accepted the design.

## 2. Implementation changes

| Area | Change |
|---|---|
| Collection | Per-core CPU, commit and page file, disks, drives, network, processes and GPU adapters, through a small C bridge |
| Engine | Background sampling with separate intervals, a bounded queue, collector health, and history with gaps |
| Interface | Ten pages, live charts, reusable components, light and dark themes, bars that follow their container |
| Processes | Search, sorting, paging, top users. Read-only |
| Settings | Theme, motion, intervals, chart history and startup page; validated and saved |
| Programs | `wilsoft_monitor.exe` (no console) and `wilsoft_monitor_cli.exe` |
| Command line | `--version`, `--probe` and `--bench` kept; `--report`, `--check` and `--collectors` added |

Three changes affect existing behaviour:

- `wilsoft_monitor.exe` no longer accepts the diagnostic options. Use `wilsoft_monitor_cli.exe`.
- The project now contains C code. Phase 01 had none.
- `ui.tokens` is now a declared dependency. It was already locked as part of `ui`, so nothing new was downloaded.

Decisions and their costs are listed in [ARCHITECTURE.md](../ARCHITECTURE.md).

## 3. Screenshots

Captured from the running app with live data.

![Overview](screenshots/overview.png)
![CPU](screenshots/cpu.png)
![Processes](screenshots/processes.png)

More in [screenshots/](screenshots/). Results and defects are in [ui-visual-qa.md](ui-visual-qa.md).

## 4. Verified Windows APIs

`kernel32`, `advapi32`, `pdh`, `iphlpapi` and `dxgi` calls were exercised live. The full list is in [windows-api-matrix.md](windows-api-matrix.md).

## 5. Supported and unsupported metrics

| Supported | Not supported |
|---|---|
| Total and per-core CPU, user, kernel, average clock | GPU utilization |
| Physical memory, commit, page file, kernel pools | System-wide GPU memory in use |
| Drive capacity, disk throughput and active time | Process status |
| Adapter status, link speed and throughput | Network drive capacity |
| Process CPU, working set and private memory | Details of protected processes |
| GPU name, memory size and this app's own use | Temperature and battery |

Without administrator rights, 164 of 295 processes gave details. The rest show a dash.

## 6. Test results

| Check | Result |
|---|---|
| `blood check` | Pass |
| `blood test` | 56 passed, 0 failed (20 from Phase 01, 36 new) |
| `blood lint` | 0 findings |
| Both release builds | Pass |
| `--check` (live, this computer) | 11 passed, 0 failed |
| Sanitizer run of the C bridge | No reports |

Not tested: processor groups beyond one, removable or disconnected drives, adapter removal on real hardware, and other Windows versions. Adapter removal, counter resets and PID reuse are covered by automated tests with fixed inputs.

## 7. Benchmark results

| Measure | Result |
|---|---|
| Launch to window | 145 ms median |
| Window memory | 140 MiB working set, 167 MiB private |
| CPU over 60 s | 0.90% of one core |
| Main collector, p95 | 1.77 ms |
| Process collector, p95 | 11.41 ms |
| UI thread reply, p99 | 1.45 ms |
| Long session | No leak found in 30.6 minutes of running time, paused seven times by standby |

Method and full figures: [performance-profile.md](performance-profile.md).

## 8. Phase 01 and Phase 02

Memory is unchanged within normal variation. CPU use rose from 0.52% to 0.90% of one core while collecting far more data. The desktop program grew by 32% to 2.29 MB. See [benchmark-comparison.md](benchmark-comparison.md).

## 9. Graphics memory investigation

- An almost empty window uses 132 MiB, so the cost is the graphics runtime, not the monitor.
- The ClearType text atlas is 48 MiB of that, measured by turning it off.
- Live collection adds about 7 MiB; charts and the process table add 1 to 4 MiB.
- About 52 MiB of the runtime's use was not broken down further.
- Other buffer sizes are fixed in the Blood runtime, which was not patched.

## 10. Security findings

No open high or medium findings. Three low-severity limits are recorded in [ffi-security-audit.md](ffi-security-audit.md). Monitoring is read-only, needs no elevation, and makes no network connections.

The screenshots show this computer's name and the names of running programs. Review them before sharing the repository.

## 11. Outstanding items

| Item | Needed from |
|---|---|
| Check 100%, 125% and 200% scaling | A person changing the display setting |
| Run for several uninterrupted hours to rule out slow growth and explain the higher CPU use (2.4% of one core) in the long session | Computer left awake, lid open |
| Decide on ClearType: sharper text at low scaling, or 48 MiB less memory | Project owner |
| Supply the original Wilsoft Labs logo | Project owner |
| Decide whether to bundle Inter and JetBrains Mono | Project owner |

## 12. Recommended Phase 03 scope

1. Validate the Windows GPU counters against Task Manager, then add GPU load and memory.
2. Close the scaling, keyboard and screen reader checks.
3. Apply the ClearType decision, ideally through a documented Blood setting.
4. Add threshold alerts and export to CSV or JSON.
5. Add battery readings where Windows provides them without elevation.
6. Sign and package the programs, and run the checks automatically on each change.

Phase 03 has not been started and needs explicit approval.
