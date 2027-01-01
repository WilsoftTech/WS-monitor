# Windows API Matrix

Every operating system call the monitor makes, verified live on Windows 11 Pro (build 26300.10251, x86-64) on 2027-01-01. All calls are read-only and work without administrator rights.

## Calls by metric

| Metric | API | Library | Notes |
|---|---|---|---|
| Overall CPU, user, kernel | `GetSystemTimes` | kernel32 | Cumulative; kernel time includes idle |
| Per-processor CPU | PDH `\Processor Information(g,i)\% Processor Time`, `% Privileged Time`, `% User Time` | pdh | Raw counters; covers all processor groups |
| Effective clock | PDH `\Processor Information(_Total)\% Processor Performance` × base clock | pdh | Average over all cores, not a per-core clock |
| Physical cores, logical processors, groups | `GetLogicalProcessorInformationEx`, `GetActiveProcessorCount`, `GetActiveProcessorGroupCount` | kernel32 | Physical and logical are counted separately |
| Base clock, CPU model, Windows version | `RegGetValueA/W` | advapi32 | Read-only, typed, bounded buffers |
| Physical memory | `GlobalMemoryStatusEx` | kernel32 | |
| Commit, cache, kernel pools, object counts | `K32GetPerformanceInfo` | kernel32 | |
| Page file use | `K32EnumPageFilesW` | kernel32 | |
| Drive type and capacity | `GetLogicalDrives`, `GetDriveTypeW`, `GetDiskFreeSpaceExW` | kernel32 | Network drives are listed but not queried |
| Disk throughput and active time | PDH `\PhysicalDisk(*)` read bytes, write bytes, `% Idle Time` | pdh | |
| Network adapters | `GetIfTable2`, `FreeMibTable` | iphlpapi | Counters only; no packets |
| Processes | `CreateToolhelp32Snapshot`, `OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION)`, `GetProcessTimes`, `K32GetProcessMemoryInfo` | kernel32 | Name, PID, times and memory only |
| GPU adapters | `CreateDXGIFactory1`, `IDXGIAdapter1::GetDesc1`, `IDXGIAdapter3::QueryVideoMemoryInfo` | dxgi | Usage figure covers this app only |
| Uptime, architecture, computer name | `GetTickCount64`, `GetNativeSystemInfo`, `GetComputerNameA` | kernel32 | |

## Memory definitions

All sizes use binary units (1 GiB = 1,073,741,824 bytes).

| Term | Meaning |
|---|---|
| Physical memory | RAM visible to Windows. Used = total − available |
| Commit charge | Memory Windows has promised to programs, backed by RAM or the page file. Its limit can exceed installed RAM |
| Page file in use | The part of the page file that currently holds data. Not the same as commit charge |
| Working set | A process's pages in RAM now, including pages shared with other processes. Summing it double-counts |
| Private memory | Memory committed to one process alone, in RAM or not |

## Not supported

| Metric | Reason |
|---|---|
| GPU utilization and system-wide GPU memory | Windows exposes `GPU Engine` and `GPU Adapter Memory` counters, and both returned data here. Their aggregation has not been validated, so nothing is shown |
| Process status (running, suspended) | None of the calls above report it reliably |
| Details of protected processes | Windows denies access to a standard user; the table shows a dash |
| Network drive capacity | An unreachable share can block for many seconds |
| Per-core clock speed, temperature, battery | Not collected in this phase |

## Behaviours worth knowing

- **Parked processors.** Windows advances a core's idle counter only when the core wakes. A core parked for the whole interval looks 100% busy if idle time is trusted alone. When idle, user and kernel time miss the interval by more than 5 points, the monitor uses user + kernel time instead.
- **First PDH read.** It loads counter libraries and took 269 to 1,017 ms here. All collection runs on a background task, so the window never waits for it.
- **Clock granularity.** Windows accounts CPU time in 15.6 ms ticks. The first CPU delta after launch is shorter than that and is discarded.
- **Hot-plugged disks.** Adding or removing a physical disk while the app runs was not tested.
