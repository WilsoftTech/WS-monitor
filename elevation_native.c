// Starts the elevated helper and receives its one reply, or the stream of a surface scan (C23). Runs without administrator rights.
//
// - The pipe accepts one local connection, from an administrator process only, and the sender must be
//   the process started here.
// - The helper is found beside this program by full path. Nothing from the caller reaches its command line except a disk number
//   and whether a scan is quick or full.
// - Closing the pipe is the only signal to a running scan. Nothing is ever sent to the helper.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <sddl.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Keep in step with `elevation_failure` in elevation.blood.
enum { WSE_OK, WSE_SETUP, WSE_MISSING, WSE_DECLINED, WSE_NOT_STARTED, WSE_TIMEOUT, WSE_NO_REPLY, WSE_WRONG_PROCESS };
enum { WSE_WAIT_MS = 30000, WSE_PATH = 1024 };

static uint32_t left(ULONGLONG deadline) {
    ULONGLONG now = GetTickCount64();
    return now >= deadline ? 0 : (uint32_t)(deadline - now);
}

// Waits for an overlapped operation. On timeout it is cancelled and waited out, because Windows
// would otherwise write into memory that is no longer ours.
static int finish(HANDLE pipe, OVERLAPPED *o, HANDLE process, ULONGLONG deadline, DWORD *got, uint32_t *stage, uint32_t *error) {
    HANDLE both[2] = { o->hEvent, process };
    DWORD w = WaitForMultipleObjects(process ? 2 : 1, both, FALSE, left(deadline));
    if (w == WAIT_OBJECT_0 + 1) w = WaitForSingleObject(o->hEvent, 0); // the reply may have arrived first
    if (w != WAIT_OBJECT_0) {
        DWORD code = STILL_ACTIVE;
        if (process) GetExitCodeProcess(process, &code);
        *stage = code == STILL_ACTIVE ? WSE_TIMEOUT : WSE_NO_REPLY;
        *error = code == STILL_ACTIVE ? 0 : code;
        CancelIoEx(pipe, o);
        GetOverlappedResult(pipe, o, got, TRUE);
        return 0;
    }
    if (GetOverlappedResult(pipe, o, got, FALSE)) return 1;
    *stage = WSE_NO_REPLY;
    *error = GetLastError();
    return 0;
}

// Waits for the started helper to connect, and refuses anyone else.
static int accept_helper(HANDLE pipe, HANDLE event, HANDLE process, ULONGLONG deadline, uint32_t *stage, uint32_t *error) {
    OVERLAPPED o = { .hEvent = event };
    DWORD got = 0;
    if (!ConnectNamedPipe(pipe, &o)) {
        DWORD e = GetLastError();
        if (e == ERROR_IO_PENDING) { if (!finish(pipe, &o, process, deadline, &got, stage, error)) return 0; }
        else if (e != ERROR_PIPE_CONNECTED) { *stage = WSE_NO_REPLY; *error = e; return 0; }
    }
    ULONG client = 0;
    if (!GetNamedPipeClientProcessId(pipe, &client) || client == 0 || client != GetProcessId(process)) { *stage = WSE_WRONG_PROCESS; return 0; }
    return 1;
}

static int receive(HANDLE pipe, HANDLE event, HANDLE process, uint8_t *out, DWORD size, uint32_t *stage, uint32_t *error) {
    ULONGLONG deadline = GetTickCount64() + WSE_WAIT_MS;
    if (!accept_helper(pipe, event, process, deadline, stage, error)) return 0;
    OVERLAPPED o;
    DWORD got = 0;
    for (DWORD at = 0; at < size; at += got) {
        o = (OVERLAPPED){ .hEvent = event };
        ResetEvent(event);
        got = 0;
        if (!ReadFile(pipe, out + at, size - at, NULL, &o) && GetLastError() != ERROR_IO_PENDING) { *stage = WSE_NO_REPLY; *error = GetLastError(); return 0; }
        if (!finish(pipe, &o, process, deadline, &got, stage, error)) return 0;
        if (got == 0) { *stage = WSE_NO_REPLY; return 0; }
    }
    return 1;
}

static int helper_path(wchar_t path[WSE_PATH]) {
    static const wchar_t name[] = L"wilsoft_storage_helper.exe";
    DWORD n = GetModuleFileNameW(NULL, path, WSE_PATH);
    if (n == 0 || n >= WSE_PATH) return 0;
    wchar_t *slash = wcsrchr(path, L'\\');
    if (!slash || (size_t)(slash + 1 - path) + sizeof(name) / sizeof(*name) > WSE_PATH) return 0;
    memcpy(slash + 1, name, sizeof(name));
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// One running helper. `o`, `event` and `buf` belong to Windows while `pending` is set.
typedef struct {
    HANDLE pipe, event, process, awake;
    OVERLAPPED o;
    ULONGLONG deadline;
    int pending;
    uint8_t buf[4096];
} Helper;

static void close_helper(Helper *h) {
    if (h->pending) {
        DWORD got = 0;
        CancelIoEx(h->pipe, &h->o);
        GetOverlappedResult(h->pipe, &h->o, &got, TRUE);
        h->pending = 0;
    }
    if (h->awake) {
        PowerClearRequest(h->awake, PowerRequestSystemRequired);
        CloseHandle(h->awake);
    }
    if (h->process) CloseHandle(h->process);
    if (h->event) CloseHandle(h->event);
    if (h->pipe) CloseHandle(h->pipe);
    h->process = h->event = h->pipe = h->awake = NULL;
}

// Creates the pipe and starts the helper, which blocks while Windows asks for consent. `scan` is NULL for a health reading.
static int start_helper(Helper *h, uint32_t disk, const wchar_t *scan, uint32_t *stage, uint32_t *error) {
    *stage = WSE_SETUP;
    *error = 0;
    memset(h, 0, sizeof(*h));
    wchar_t path[WSE_PATH], pipe_name[80], args[80];
    uint64_t id[2];
    if (!helper_path(path)) { *stage = WSE_MISSING; return 0; }
    if (BCryptGenRandom(NULL, (PUCHAR)id, sizeof(id), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) { *error = ERROR_GEN_FAILURE; return 0; }
    swprintf(pipe_name, 80, L"\\\\.\\pipe\\wilsoft-storage-%016llx%016llx", (unsigned long long)id[0], (unsigned long long)id[1]);
    if (scan) swprintf(args, 80, L"2 %u %016llx%016llx %ls", disk, (unsigned long long)id[0], (unsigned long long)id[1], scan);
    else swprintf(args, 80, L"1 %u %016llx%016llx", disk, (unsigned long long)id[0], (unsigned long long)id[1]);

    // Only administrators may connect, so ordinary programs of the same user cannot. 0x120196 is generic write
    // plus FILE_READ_ATTRIBUTES, which CreateFile always asks for as well.
    SECURITY_ATTRIBUTES sa = { .nLength = sizeof(sa) };
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;0x120196;;;BA)", SDDL_REVISION_1, &sa.lpSecurityDescriptor, NULL)) { *error = GetLastError(); return 0; }
    HANDLE pipe = CreateNamedPipeW(pipe_name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                   PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0, 4096, 0, &sa);
    if (pipe == INVALID_HANDLE_VALUE) *error = GetLastError();
    LocalFree(sa.lpSecurityDescriptor);
    if (pipe == INVALID_HANDLE_VALUE) return 0;
    h->pipe = pipe;
    h->event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!h->event) { *error = GetLastError(); close_helper(h); return 0; }

    // Consent appears in front only when it belongs to the window the user is working in.
    HWND front = GetForegroundWindow();
    DWORD owner = 0;
    if (front) GetWindowThreadProcessId(front, &owner);
    SHELLEXECUTEINFOW run = { .cbSize = sizeof(run), .fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI,
                              .hwnd = owner == GetCurrentProcessId() ? front : NULL, .lpVerb = L"runas", .lpFile = path, .lpParameters = args, .nShow = SW_HIDE };
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    BOOL started = ShellExecuteExW(&run);
    DWORD start_error = started ? 0 : GetLastError();
    if (SUCCEEDED(com)) CoUninitialize();
    if (!started || !run.hProcess) {
        *stage = start_error == ERROR_CANCELLED ? WSE_DECLINED : WSE_NOT_STARTED;
        *error = start_error;
        close_helper(h);
        return 0;
    }
    h->process = run.hProcess;
    return 1;
}

// Blocks while Windows asks for consent and the disk answers. Never call it from the window's thread.
int32_t wse_read(uint32_t disk, uint8_t *out, size_t size, uint32_t *stage, uint32_t *error) {
    memset(out, 0, size);
    if (size == 0 || size > 65536) { *stage = WSE_SETUP; *error = ERROR_INVALID_PARAMETER; return 0; }
    Helper h;
    if (!start_helper(&h, disk, NULL, stage, error)) return 0;
    int32_t ok = receive(h.pipe, h.event, h.process, out, (DWORD)size, stage, error);
    if (ok) *stage = WSE_OK; else memset(out, 0, size);
    close_helper(&h);
    return ok;
}

// ---- Surface scan ----
// Asks Windows not to sleep by itself until the scan is closed. The screen may still turn off, and the user can still
// put the computer to sleep. A scan without this request is still useful, so a failure is not reported.
// Windows drops the request by itself if this program ends.
static HANDLE keep_awake(void) {
    wchar_t why[] = L"A disk surface scan is running.";
    REASON_CONTEXT reason = { .Version = POWER_REQUEST_CONTEXT_VERSION, .Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING, .Reason.SimpleReasonString = why };
    HANDLE r = PowerCreateRequest(&reason);
    if (r == INVALID_HANDLE_VALUE) return NULL;
    if (PowerSetRequest(r, PowerRequestSystemRequired)) return r;
    CloseHandle(r);
    return NULL;
}

// Starts a scan and waits for the helper to connect. Returns 0 on failure, otherwise a value for the two calls
// below, which must come from one thread at a time and end with wse_scan_close.
uint64_t wse_scan_open(uint32_t disk, uint32_t full, uint32_t *stage, uint32_t *error) {
    Helper *h = HeapAlloc(GetProcessHeap(), 0, sizeof(*h));
    if (!h) { *stage = WSE_SETUP; *error = ERROR_NOT_ENOUGH_MEMORY; return 0; }
    if (start_helper(h, disk, full ? L"full" : L"quick", stage, error)) {
        if (accept_helper(h->pipe, h->event, h->process, GetTickCount64() + WSE_WAIT_MS, stage, error)) {
            h->awake = keep_awake();
            h->deadline = GetTickCount64() + WSE_WAIT_MS;
            *stage = WSE_OK;
            return (uint64_t)(uintptr_t)h;
        }
        close_helper(h);
    }
    HeapFree(GetProcessHeap(), 0, h);
    return 0;
}

// Returns 1 with `got` bytes, 2 when nothing arrived within a moment, or 0 when nothing more will come.
int32_t wse_scan_read(uint64_t scan, uint8_t *out, size_t size, uint32_t *got, uint32_t *stage, uint32_t *error) {
    Helper *h = (Helper *)(uintptr_t)scan;
    *got = *error = 0;
    *stage = WSE_SETUP;
    if (!h || size < sizeof(h->buf)) { *error = ERROR_INVALID_PARAMETER; return 0; }
    DWORD n = 0, e = 0;
    if (!h->pending) {
        h->o = (OVERLAPPED){ .hEvent = h->event };
        ResetEvent(h->event);
        h->pending = 1;
        if (!ReadFile(h->pipe, h->buf, sizeof(h->buf), NULL, &h->o) && (e = GetLastError()) != ERROR_IO_PENDING) h->pending = 0;
    }
    if (h->pending) {
        if (WaitForSingleObject(h->event, 200) != WAIT_OBJECT_0) {
            if (GetTickCount64() < h->deadline) return 2;
            *stage = WSE_TIMEOUT;
            return 0;
        }
        h->pending = 0;
        e = GetOverlappedResult(h->pipe, &h->o, &n, FALSE) ? 0 : GetLastError();
    }
    if (e == 0 && n > 0) {
        memcpy(out, h->buf, n);
        *got = n;
        h->deadline = GetTickCount64() + WSE_WAIT_MS;
        *stage = WSE_OK;
        return 1;
    }
    DWORD code = e;
    if (WaitForSingleObject(h->process, 1000) == WAIT_OBJECT_0) GetExitCodeProcess(h->process, &code);
    *stage = WSE_NO_REPLY;
    *error = code;
    return 0;
}

void wse_scan_close(uint64_t scan) {
    Helper *h = (Helper *)(uintptr_t)scan;
    if (!h) return;
    close_helper(h);
    HeapFree(GetProcessHeap(), 0, h);
}
