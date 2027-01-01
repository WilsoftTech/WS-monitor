# Performance Profile

Measured on 2027-01-01 with the release build of version 0.2.0.

| Item | Value |
|---|---|
| Computer | Intel Core Ultra 5 115U (8 cores, 10 logical), 15.58 GiB RAM, Intel integrated graphics |
| System | Windows 11 Pro, build 26300.10251, 1920 × 1200 at 150% scaling |
| Compiler | Blood 0.0.29, Clang 23.1.7 |
| Load | Normal desktop use: about 295 processes, 76 to 80% of RAM in use |

**Main finding:** the window uses about 140 MiB, and about 132 MiB of that is there before the monitor shows any data. One runtime feature, the ClearType text atlas, accounts for 48 MiB.

## Memory by variant

Each variant ran for 12 s before sampling. Sizes are MiB.

| Variant | Working set | Private | Peak working set | Handles | Threads |
|---|---|---|---|---|---|
| A. Collectors only, no window | 17.3 | 7.7 | not recorded | 235 | not recorded |
| B. Minimal window | 131.8 | 157.5 | 131.8 | 272 | 11 |
| C. Static dashboard | 132.7 | 157.5 | 132.8 | 272 | 11 |
| D. Live dashboard, no charts | 139.3 | 166.5 | 140.2 | 368 | 14 |
| E. Live, charts on Overview | 139.9 | 166.6 | 140.9 | 367 | 11 |
| E. Live, process table open | 143.4 | 175.4 | 144.3 | 385 | 12 |
| B with ClearType off | 83.6 | 109.5 | 83.7 | 272 | 11 |
| E with ClearType off | 91.5 | 118.0 | 93.6 | 368 | 14 |

## Where the memory goes

| Part | Working set | Basis |
|---|---|---|
| ClearType text atlas | 48 MiB | Measured: B with and without it. Matches three 16 MiB copies in the runtime source |
| Window swap chain | about 20 MiB | Calculated: three buffers at this window size |
| Grayscale text atlas | about 12 MiB | Calculated: three 4 MiB copies |
| Other graphics, font and window runtime | about 52 MiB | Remainder of variant B. Not broken down further |
| Live collectors and their data | about 7 MiB | Measured: D minus C |
| Charts and process table | 1 to 4 MiB | Measured: E minus D |

DXGI reported 84.2 MiB of graphics memory for this app. On integrated graphics that is ordinary RAM, so it overlaps the figures above and must not be added to them.

## Tuning options

| Option | Saving | Status |
|---|---|---|
| Turn off ClearType | 48 MiB | Works through the runtime's `BLOOD_UI_CLEARTYPE=0` environment variable. It is not in the Blood documentation, so the app does not set it. Text looked equivalent at 150% scaling; lower scaling was not checked |
| Smaller window | Up to about 20 MiB | Follows from the swap chain size; not measured |
| Fewer buffers, smaller atlas | Unknown | Fixed in the Blood runtime, which this project does not patch |

The 50 MB target from Phase 01 is not reachable with this graphics runtime: even with ClearType off, an almost empty window uses 84 MiB.

## CPU and graphics use

60-second runs. Percentages are of one core; divide by 10 for the whole processor.

| Case | CPU | GPU engines |
|---|---|---|
| Overview, live | 0.90% | 0.24% |
| Process table, live | 1.03% | 0.25% |
| Switching page every second | 0.52% | 0.24% |
| Static or minimal window (10 s) | 0.00% | 0% |

Repeat runs varied from 0.5% to 1.8%, so differences between the live cases are noise. GPU use is a single reading of the Windows `GPU Engine` counters at the end of each run.

## Startup

| Case | Result |
|---|---|
| Desktop app, launch to window (7 launches) | 120 to 180 ms, median 145 ms |
| Desktop app, first launch after an earlier build | 1,216 ms |
| Command-line program, `--version` (7 launches) | 15.0 to 38.9 ms, median 17.3 ms |

Live figures appear after the window, once the first performance counter read finishes (about 0.3 to 1 s).

## Collector latency

From `wilsoft_monitor_cli.exe --collectors`, in milliseconds.

| Collector | Samples | p50 | p95 | p99 | Max |
|---|---|---|---|---|---|
| CPU, memory, disk, network | 500 | 1.00 | 1.77 | 2.17 | 2.45 |
| Processes | 200 | 8.47 | 11.41 | 12.27 | 16.41 |
| Drives | 500 | 0.05 | 0.15 | 0.20 | 0.27 |
| Host, processor, GPU | 20 | 0.62 | 0.71 | 0.75 | 0.75 |

One earlier run had a single 165 ms outlier in the first row. Collection runs on a background task, so it does not hold up the window.

## Responsiveness

The UI thread was asked for a reply every 10 ms for 30 s (1,767 requests): p50 0.2 ms, p95 0.57 ms, p99 1.45 ms, maximum 45.5 ms, no timeouts. Frame timing was not measured, so no frame rate is claimed.

## 30-minute session

**Complete, but not continuous.** The app ran for 1,836 s (30.6 minutes) spread over 56 minutes, because standby paused it seven times. Paused time is not counted. The window was off-screen, and the app closed cleanly at the end.

| Measure (184 samples, one every 10 s while running) | Start | End | Range |
|---|---|---|---|
| Private memory | 166.6 MiB | 168.0 MiB | 166.6 to 168.7 |
| Handles | 368 | 378 | 367 to 383 |
| GDI objects | 9 | 9 | 9 |
| Threads | 14 | 10 | 8 to 14 |
| Working set | 139.7 MiB | 42.1 MiB | 41.5 to 141.9 |

- **No leak found.** Average handles were 378 in the first 30 samples and 376 in the last 30. After the first five minutes private memory rose by about 0.7 MiB per hour of elapsed time. That is small, but a run of several hours would be needed to rule out slow growth.
- **The working set drop is not a saving.** Private memory did not fall, which fits Windows moving idle pages out of RAM. The 140 MiB figure still applies to a window in use.
- **Standby was handled.** The app resumed every time and answered every check.
- **CPU** averaged about 2.4% of one core over the running time, higher than the 0.9% in the 60 s runs. The cause was not investigated; repeated standby and resume is a possible factor.

Two earlier attempts fell short. One reached about 20 minutes of running time because of standby, and also showed no leak. The other ended after about 200 s with a normal exit, within seconds of two other test windows. Most likely someone closed them. Neither later run, where the window could not be reached, exited early.

## Repeating these measurements

```powershell
scripts\measure_gui.ps1 -Exe build\wilsoft_monitor.exe -Mode startup -Runs 7
scripts\measure_gui.ps1 -Exe build\wilsoft_monitor.exe -AppArgs "--profile static"
scripts\measure_gui.ps1 -Exe build\wilsoft_monitor.exe -Mode session -Seconds 1830 -OffScreen -Csv session.csv
```

Profiles are `minimal`, `static`, `nocharts` and the default. `-OffScreen` parks the window outside the desktop, where it keeps drawing but cannot be closed by accident.
