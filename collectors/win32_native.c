// Wilsoft System Monitor — Read-Only Native Windows ABI Bridge (C23)
//
// Why this file exists: MIB_IF_ROW2, SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX, PDH and DXGI COM use
// unions, bitfields, callbacks and vtables that Blood's `extern service` cannot declare safely.
// The bridge compiles against the official SDK headers and copies results into flat structs.
//
// Division of labour: this file returns RAW cumulative counters and identifiers only. Every delta,
// percentage, rate, reset check and PID-reuse decision lives in Blood (telemetry.blood) under test.
// The single exception is "% Processor Performance", whose two-part formula PDH must evaluate.
//
// Security invariants:
// - Read-only. No process termination, registry writes, device writes or network sends.
// - PROCESS_QUERY_LIMITED_INFORMATION is the only process right requested.
// - No command lines, environment blocks, window titles or packets are read.
// - Every handle, query, table and COM object is released on every path.
// - Callers pass element capacities; nothing is written past them.

#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <initguid.h>
#include <dxgi1_4.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WSM_MAX_CORES 256u
#define WSM_NAME_CAP  128u

static void wsm_utf8(const wchar_t *src, uint8_t *dst, int cap) {
    dst[0] = 0;
    if (!src || !src[0]) return;
    // On truncation WideCharToMultiByte returns 0 and may leave a split character: report no name.
    if (WideCharToMultiByte(CP_UTF8, 0, src, -1, (char *)dst, cap, NULL, NULL) <= 0) dst[0] = 0;
}

static uint64_t wsm_ft(FILETIME ft) {
    return ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

// ---- 1. CPU topology ----
typedef struct {
    uint32_t logical_processors;
    uint32_t physical_cores;
    uint32_t processor_groups;
    uint32_t base_mhz;
} WsmCpuTopology;
_Static_assert(sizeof(WsmCpuTopology) == 16, "abi");

int32_t wsm_cpu_topology(WsmCpuTopology *out) {
    memset(out, 0, sizeof(*out));
    out->logical_processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    out->processor_groups = GetActiveProcessorGroupCount();

    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, NULL, &len);
    uint8_t *buf = len > 0 && len <= (1u << 20) ? calloc(1, len) : NULL;
    if (buf) {
        if (GetLogicalProcessorInformationEx(RelationProcessorCore,
                (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)buf, &len)) {
            const DWORD head = offsetof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX, Processor);
            for (DWORD at = 0; at + head <= len;) {
                const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *e =
                    (const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)(buf + at);
                if (e->Size < head || e->Size > len - at) break;
                out->physical_cores++; // one RelationProcessorCore record per physical core
                at += e->Size;
            }
        }
        free(buf);
    }

    DWORD mhz = 0, size = sizeof(mhz);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
            L"~MHz", RRF_RT_REG_DWORD, NULL, &mhz, &size) == ERROR_SUCCESS) {
        out->base_mhz = mhz;
    }
    return out->logical_processors > 0;
}

// ---- 2. PDH raw counters: per-processor time and per-disk I/O ----
typedef struct {
    uint32_t group;
    uint32_t index;
    uint32_t valid;
    uint32_t reserved;
    uint64_t idle_100ns;   // "% Processor Time" is an inverse timer: its raw value is idle time
    uint64_t kernel_100ns;
    uint64_t user_100ns;
    uint64_t time_100ns;
} WsmCoreRaw;
_Static_assert(sizeof(WsmCoreRaw) == 48, "abi");

typedef struct {
    uint8_t name[64];
    uint32_t valid;
    uint32_t reserved;
    uint64_t read_bytes;
    uint64_t write_bytes;
    uint64_t idle_100ns;
    uint64_t time_100ns;
} WsmDiskRaw;
_Static_assert(sizeof(WsmDiskRaw) == 104, "abi");

typedef struct {
    uint32_t core_count;
    uint32_t disk_count;
    uint32_t disks_ok;
    uint32_t performance_ok;
    double performance_pct;
} WsmPerfInfo;
_Static_assert(sizeof(WsmPerfInfo) == 24, "abi");

typedef struct {
    uint32_t group, index;
    PDH_HCOUNTER idle, kernel, user;
} WsmCoreCounter;

// PDH queries are not safe for concurrent use, so the lock covers every access.
static SRWLOCK g_pdh_lock = SRWLOCK_INIT;
static PDH_HQUERY g_query;
static WsmCoreCounter g_cores[WSM_MAX_CORES];
static uint32_t g_core_count;
static PDH_HCOUNTER g_disk_read, g_disk_write, g_disk_idle, g_perf;

static PDH_HCOUNTER wsm_add(const wchar_t *path) {
    PDH_HCOUNTER c = NULL;
    return PdhAddEnglishCounterW(g_query, path, 0, &c) == ERROR_SUCCESS ? c : NULL;
}

static void wsm_pdh_close_locked(void) {
    if (g_query) PdhCloseQuery(g_query); // also frees every counter in the query
    g_query = NULL;
    g_core_count = 0;
    g_disk_read = g_disk_write = g_disk_idle = g_perf = NULL;
}

static int wsm_pdh_open_locked(void) {
    if (g_query) return 1;
    if (PdhOpenQueryW(NULL, 0, &g_query) != ERROR_SUCCESS) { g_query = NULL; return 0; }
    WORD groups = GetActiveProcessorGroupCount();
    for (WORD g = 0; g < groups; g++) {
        DWORD n = GetActiveProcessorCount(g);
        for (DWORD i = 0; i < n && g_core_count < WSM_MAX_CORES; i++) {
            wchar_t p[96];
            WsmCoreCounter *c = &g_cores[g_core_count++];
            c->group = g;
            c->index = i;
            swprintf(p, 96, L"\\Processor Information(%u,%lu)\\%% Processor Time", g, i);
            c->idle = wsm_add(p);
            swprintf(p, 96, L"\\Processor Information(%u,%lu)\\%% Privileged Time", g, i);
            c->kernel = wsm_add(p);
            swprintf(p, 96, L"\\Processor Information(%u,%lu)\\%% User Time", g, i);
            c->user = wsm_add(p);
        }
    }
    g_disk_read = wsm_add(L"\\PhysicalDisk(*)\\Disk Read Bytes/sec");
    g_disk_write = wsm_add(L"\\PhysicalDisk(*)\\Disk Write Bytes/sec");
    g_disk_idle = wsm_add(L"\\PhysicalDisk(*)\\% Idle Time");
    g_perf = wsm_add(L"\\Processor Information(_Total)\\% Processor Performance");
    return 1;
}

void wsm_pdh_close(void) {
    AcquireSRWLockExclusive(&g_pdh_lock);
    wsm_pdh_close_locked();
    ReleaseSRWLockExclusive(&g_pdh_lock);
}

static int wsm_status_ok(DWORD s) { return s == PDH_CSTATUS_VALID_DATA || s == PDH_CSTATUS_NEW_DATA; }

static int wsm_raw(PDH_HCOUNTER c, PDH_RAW_COUNTER *out) {
    return c && PdhGetRawCounterValue(c, NULL, out) == ERROR_SUCCESS && wsm_status_ok(out->CStatus);
}

static PDH_RAW_COUNTER_ITEM_W *wsm_raw_array(PDH_HCOUNTER c, DWORD *count) {
    DWORD size = 0;
    *count = 0;
    if (!c || PdhGetRawCounterArrayW(c, &size, count, NULL) != (PDH_STATUS)PDH_MORE_DATA) return NULL;
    if (size == 0 || size > (1u << 20)) return NULL;
    PDH_RAW_COUNTER_ITEM_W *items = malloc(size);
    if (!items) return NULL;
    if (PdhGetRawCounterArrayW(c, &size, count, items) != ERROR_SUCCESS) { free(items); return NULL; }
    return items;
}

static const PDH_RAW_COUNTER *wsm_find(const PDH_RAW_COUNTER_ITEM_W *items, DWORD n, const wchar_t *name) {
    for (DWORD i = 0; items && i < n; i++) {
        if (wcscmp(items[i].szName, name) == 0 && wsm_status_ok(items[i].RawValue.CStatus)) return &items[i].RawValue;
    }
    return NULL;
}

int32_t wsm_perf_collect(WsmCoreRaw *cores, size_t core_cap, WsmDiskRaw *disks, size_t disk_cap, WsmPerfInfo *info) {
    memset(info, 0, sizeof(*info));
    AcquireSRWLockExclusive(&g_pdh_lock);
    if (!wsm_pdh_open_locked() || PdhCollectQueryData(g_query) != ERROR_SUCCESS) {
        wsm_pdh_close_locked(); // reopen from scratch next time
        ReleaseSRWLockExclusive(&g_pdh_lock);
        return 0;
    }
    for (uint32_t i = 0; i < g_core_count && i < core_cap; i++) {
        WsmCoreRaw *d = &cores[i];
        memset(d, 0, sizeof(*d));
        d->group = g_cores[i].group;
        d->index = g_cores[i].index;
        PDH_RAW_COUNTER idle, kernel, user;
        if (wsm_raw(g_cores[i].idle, &idle) && wsm_raw(g_cores[i].kernel, &kernel) && wsm_raw(g_cores[i].user, &user)) {
            d->idle_100ns = (uint64_t)idle.FirstValue;
            d->time_100ns = (uint64_t)idle.SecondValue;
            d->kernel_100ns = (uint64_t)kernel.FirstValue;
            d->user_100ns = (uint64_t)user.FirstValue;
            d->valid = 1;
        }
        info->core_count++;
    }

    DWORD nr = 0, nw = 0, ni = 0;
    PDH_RAW_COUNTER_ITEM_W *r = wsm_raw_array(g_disk_read, &nr);
    PDH_RAW_COUNTER_ITEM_W *w = wsm_raw_array(g_disk_write, &nw);
    PDH_RAW_COUNTER_ITEM_W *id = wsm_raw_array(g_disk_idle, &ni);
    info->disks_ok = r && w;
    for (DWORD i = 0; r && w && i < nr && info->disk_count < disk_cap; i++) {
        if (wcscmp(r[i].szName, L"_Total") == 0) continue;
        WsmDiskRaw *d = &disks[info->disk_count++];
        memset(d, 0, sizeof(*d));
        wsm_utf8(r[i].szName, d->name, sizeof(d->name));
        const PDH_RAW_COUNTER *wr = wsm_find(w, nw, r[i].szName);
        const PDH_RAW_COUNTER *idl = wsm_find(id, ni, r[i].szName);
        if (wr && wsm_status_ok(r[i].RawValue.CStatus)) {
            d->read_bytes = (uint64_t)r[i].RawValue.FirstValue;
            d->write_bytes = (uint64_t)wr->FirstValue;
            d->valid = 1;
        }
        if (idl) { // time_100ns stays 0 when activity is unavailable
            d->idle_100ns = (uint64_t)idl->FirstValue;
            d->time_100ns = (uint64_t)idl->SecondValue;
        }
    }
    free(r);
    free(w);
    free(id);

    PDH_FMT_COUNTERVALUE v;
    if (g_perf && PdhGetFormattedCounterValue(g_perf, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, NULL, &v) == ERROR_SUCCESS &&
        wsm_status_ok(v.CStatus)) {
        info->performance_pct = v.doubleValue;
        info->performance_ok = 1;
    }
    ReleaseSRWLockExclusive(&g_pdh_lock);
    return 1;
}

// ---- 3. Commit charge and page files ----
typedef struct {
    uint64_t commit_bytes;
    uint64_t commit_limit_bytes;
    uint64_t commit_peak_bytes;
    uint64_t cache_bytes;
    uint64_t kernel_paged_bytes;
    uint64_t kernel_nonpaged_bytes;
    uint64_t pagefile_total_bytes;
    uint64_t pagefile_used_bytes;
    uint32_t pagefile_ok;
    uint32_t handle_count;
    uint32_t process_count;
    uint32_t thread_count;
} WsmPerfMemory;
_Static_assert(sizeof(WsmPerfMemory) == 80, "abi");

typedef struct { uint64_t total, used; } WsmPageSum;

static BOOL CALLBACK wsm_pagefile_cb(LPVOID ctx, PENUM_PAGE_FILE_INFORMATION info, LPCWSTR name) {
    (void)name;
    WsmPageSum *s = ctx;
    s->total += info->TotalSize;
    s->used += info->TotalInUse;
    return TRUE;
}

int32_t wsm_perf_memory(WsmPerfMemory *out) {
    memset(out, 0, sizeof(*out));
    PERFORMANCE_INFORMATION pi = { .cb = sizeof(pi) };
    if (!K32GetPerformanceInfo(&pi, sizeof(pi))) return 0;
    const uint64_t ps = pi.PageSize;
    out->commit_bytes = pi.CommitTotal * ps;
    out->commit_limit_bytes = pi.CommitLimit * ps;
    out->commit_peak_bytes = pi.CommitPeak * ps;
    out->cache_bytes = pi.SystemCache * ps;
    out->kernel_paged_bytes = pi.KernelPaged * ps;
    out->kernel_nonpaged_bytes = pi.KernelNonpaged * ps;
    out->handle_count = pi.HandleCount;
    out->process_count = pi.ProcessCount;
    out->thread_count = pi.ThreadCount;
    WsmPageSum sum = { 0 };
    if (K32EnumPageFilesW(wsm_pagefile_cb, &sum)) {
        out->pagefile_total_bytes = sum.total * ps;
        out->pagefile_used_bytes = sum.used * ps;
        out->pagefile_ok = 1;
    }
    return 1;
}

// ---- 4. Volumes ----
typedef struct {
    uint32_t letter;
    uint32_t drive_type;
    uint32_t state; // 0 = not ready / inaccessible, 1 = sized, 2 = not polled (network drive)
    uint32_t reserved;
    uint64_t total_bytes;
    uint64_t free_bytes;      // all free space on the volume
    uint64_t available_bytes; // free space available to this user (quota-aware)
} WsmVolumeRaw;
_Static_assert(sizeof(WsmVolumeRaw) == 40, "abi");

int32_t wsm_volumes(WsmVolumeRaw *out, size_t cap, uint32_t *count) {
    *count = 0;
    DWORD mask = GetLogicalDrives();
    if (mask == 0) return 0;
    DWORD old = 0;
    BOOL mode_set = SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &old);
    for (uint32_t i = 0; i < 26 && *count < cap; i++) {
        if (!(mask & (1u << i))) continue;
        wchar_t root[4] = { (wchar_t)(L'A' + i), L':', L'\\', 0 };
        WsmVolumeRaw *v = &out[(*count)++];
        memset(v, 0, sizeof(*v));
        v->letter = 'A' + i;
        v->drive_type = GetDriveTypeW(root);
        if (v->drive_type == DRIVE_REMOTE) { // an unreachable share can block for many seconds
            v->state = 2;
            continue;
        }
        ULARGE_INTEGER avail, total, free_all;
        if (GetDiskFreeSpaceExW(root, &avail, &total, &free_all)) {
            v->state = 1;
            v->total_bytes = total.QuadPart;
            v->free_bytes = free_all.QuadPart;
            v->available_bytes = avail.QuadPart;
        }
    }
    if (mode_set) SetThreadErrorMode(old, NULL);
    return 1;
}

// ---- 5. Network interfaces ----
typedef struct {
    uint8_t name[WSM_NAME_CAP];
    uint64_t luid;
    uint32_t if_type;
    uint32_t oper_status;
    uint32_t hardware;
    uint32_t reserved;
    uint64_t rx_link_bps;
    uint64_t tx_link_bps;
    uint64_t rx_bytes;
    uint64_t tx_bytes;
} WsmNetRaw;
_Static_assert(sizeof(WsmNetRaw) == 184, "abi");

int32_t wsm_net_ifaces(WsmNetRaw *out, size_t cap, uint32_t *count) {
    *count = 0;
    PMIB_IF_TABLE2 table = NULL;
    if (GetIfTable2(&table) != NO_ERROR || !table) return 0;
    for (ULONG i = 0; i < table->NumEntries && *count < cap; i++) {
        const MIB_IF_ROW2 *row = &table->Table[i];
        if (row->Type == IF_TYPE_SOFTWARE_LOOPBACK || row->InterfaceAndOperStatusFlags.FilterInterface) continue;
        // Physical adapters are always listed; virtual ones only while their link is up.
        const uint32_t hw = row->InterfaceAndOperStatusFlags.HardwareInterface ? 1u : 0u;
        if (!hw && row->OperStatus != IfOperStatusUp) continue;
        WsmNetRaw *d = &out[(*count)++];
        memset(d, 0, sizeof(*d));
        wsm_utf8(row->Alias[0] ? row->Alias : row->Description, d->name, sizeof(d->name));
        d->luid = row->InterfaceLuid.Value;
        d->if_type = row->Type;
        d->oper_status = (uint32_t)row->OperStatus;
        d->hardware = hw;
        d->rx_link_bps = row->ReceiveLinkSpeed;
        d->tx_link_bps = row->TransmitLinkSpeed;
        d->rx_bytes = row->InOctets;
        d->tx_bytes = row->OutOctets;
    }
    FreeMibTable(table);
    return 1;
}

// ---- 6. Processes ----
typedef struct {
    uint32_t pid;
    uint32_t threads;
    uint32_t times_ok;
    uint32_t mem_ok;
    uint64_t created_100ns;
    uint64_t cpu_100ns;
    uint64_t working_set_bytes;
    uint64_t private_bytes;
    uint8_t name[WSM_NAME_CAP];
} WsmProcessRaw;
_Static_assert(sizeof(WsmProcessRaw) == 176, "abi");

// `total` counts every process seen, so the caller can tell when `cap` truncated the list.
int32_t wsm_processes(WsmProcessRaw *out, size_t cap, uint32_t *count, uint32_t *total) {
    *count = 0;
    *total = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe = { .dwSize = sizeof(pe) };
    for (BOOL more = Process32FirstW(snap, &pe); more; more = Process32NextW(snap, &pe)) {
        if (pe.th32ProcessID == 0) continue; // System Idle pseudo-process
        (*total)++;
        if (*count >= cap) continue;
        WsmProcessRaw *d = &out[(*count)++];
        memset(d, 0, sizeof(*d));
        d->pid = pe.th32ProcessID;
        d->threads = pe.cntThreads;
        wsm_utf8(pe.szExeFile, d->name, sizeof(d->name));
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
        if (!h) continue; // protected, or already exited
        FILETIME created, exited, kernel, user;
        if (GetProcessTimes(h, &created, &exited, &kernel, &user)) {
            d->times_ok = 1;
            d->created_100ns = wsm_ft(created);
            d->cpu_100ns = wsm_ft(kernel) + wsm_ft(user);
        }
        PROCESS_MEMORY_COUNTERS_EX pmc = { .cb = sizeof(pmc) };
        if (K32GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc))) {
            d->mem_ok = 1;
            d->working_set_bytes = pmc.WorkingSetSize;
            d->private_bytes = pmc.PrivateUsage;
        }
        CloseHandle(h);
    }
    CloseHandle(snap);
    return *total > 0;
}

// ---- 7. GPU adapters ----
typedef struct {
    uint8_t name[WSM_NAME_CAP];
    uint32_t vendor_id;
    uint32_t device_id;
    uint32_t budget_ok;
    uint32_t reserved;
    uint64_t dedicated_video_bytes;
    uint64_t shared_system_bytes;
    uint64_t self_usage_bytes;  // QueryVideoMemoryInfo reports THIS process, never the whole system
    uint64_t self_budget_bytes;
} WsmGpuRaw;
_Static_assert(sizeof(WsmGpuRaw) == 176, "abi");

int32_t wsm_gpus(WsmGpuRaw *out, size_t cap, uint32_t *count) {
    *count = 0;
    IDXGIFactory1 *factory = NULL;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory)) || !factory) return 0;
    IDXGIAdapter1 *a = NULL;
    for (UINT i = 0; *count < cap && SUCCEEDED(IDXGIFactory1_EnumAdapters1(factory, i, &a)); i++) {
        DXGI_ADAPTER_DESC1 desc;
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(a, &desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
            WsmGpuRaw *d = &out[(*count)++];
            memset(d, 0, sizeof(*d));
            wsm_utf8(desc.Description, d->name, sizeof(d->name));
            d->vendor_id = desc.VendorId;
            d->device_id = desc.DeviceId;
            d->dedicated_video_bytes = desc.DedicatedVideoMemory;
            d->shared_system_bytes = desc.SharedSystemMemory;
            IDXGIAdapter3 *a3 = NULL;
            if (SUCCEEDED(IDXGIAdapter1_QueryInterface(a, &IID_IDXGIAdapter3, (void **)&a3)) && a3) {
                DXGI_QUERY_VIDEO_MEMORY_INFO m;
                if (SUCCEEDED(IDXGIAdapter3_QueryVideoMemoryInfo(a3, 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &m))) {
                    d->budget_ok = 1;
                    d->self_usage_bytes = m.CurrentUsage;
                    d->self_budget_bytes = m.Budget;
                }
                IDXGIAdapter3_Release(a3);
            }
        }
        IDXGIAdapter1_Release(a);
        a = NULL;
    }
    IDXGIFactory1_Release(factory);
    return 1;
}

// ---- 8. This process ----
typedef struct {
    uint64_t working_set_bytes;
    uint64_t peak_working_set_bytes;
    uint64_t private_bytes;
    uint32_t handle_count;
    uint32_t reserved;
} WsmSelf;
_Static_assert(sizeof(WsmSelf) == 32, "abi");

int32_t wsm_self(WsmSelf *out) {
    memset(out, 0, sizeof(*out));
    PROCESS_MEMORY_COUNTERS_EX pmc = { .cb = sizeof(pmc) };
    DWORD handles = 0;
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc))) return 0;
    if (!GetProcessHandleCount(GetCurrentProcess(), &handles)) return 0;
    out->working_set_bytes = pmc.WorkingSetSize;
    out->peak_working_set_bytes = pmc.PeakWorkingSetSize;
    out->private_bytes = pmc.PrivateUsage;
    out->handle_count = handles;
    return 1;
}
