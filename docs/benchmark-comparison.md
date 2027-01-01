# Benchmark Comparison: Phase 01 and Phase 02

Same computer, same Blood 0.0.29 toolchain. Phase 01 figures come from [phase-01-report.md](phase-01-report.md). Method and sample counts for Phase 02 are in [performance-profile.md](performance-profile.md).

| Measure | Phase 01 | Phase 02 | Change |
|---|---|---|---|
| Desktop program size | 1,735,680 bytes | 2,286,592 bytes | +32% |
| Command-line program size | Same file as desktop | 710,656 bytes | Separate program |
| `--version` startup, median | 16.63 ms (5 runs) | 17.3 ms (7 runs) | No real change |
| Desktop launch to window, median | Not measured | 145 ms (7 runs) | New |
| `--bench` average, sample and ingest | 44.08 µs | 15.9 to 43.2 µs (6 runs) | Same code path; varies with load |
| `--bench` peak memory | 8.0 MiB | 8.9 MiB | +0.9 MiB |
| Window working set | 146.8 MiB | 139.9 MiB (Overview) | −5% |
| Window private memory | 165.7 MiB | 166.6 MiB (Overview) | +1% |
| Window CPU, share of one core | 0.52% (3 s) | 0.90% (60 s) | Higher, with far more collected |
| Tests | 20 | 56 | +36 |
| Lint findings | 0 | 0 | None |

## Reading the figures

- **Memory is flat despite the added features.** The graphics runtime dominates in both phases. The small working set difference is within what Windows trims, so it is not claimed as an improvement.
- **CPU use rose** because the app now reads per-core, disk, network and process data. It is still about 0.09% of the whole processor.
- **The Phase 01 CPU figure is weak evidence.** It covered 3 seconds and a single 15.6 ms clock tick.
- **Phase 01 reported "MB"** using PowerShell's `1MB`, which is 1,048,576 bytes, so its figures compare directly with MiB here.

## Baseline repeated before Phase 02 work

Check, all 20 tests, lint and the release build passed, and the program size matched exactly. `--bench` averaged 16.86 µs with 8.9 MiB peak memory. The 0.9 MiB difference was therefore already there before any Phase 02 change.
