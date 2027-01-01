// Starts the elevated helper and receives its one reply (C23). Runs without administrator rights.
//
// - The pipe accepts one local connection, from an administrator process only, and the sender must be
//   the process started here.
// - The helper is found beside this program by full path. Nothing from the caller reaches its command line except a disk number.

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

static int receive(HANDLE pipe, HANDLE event, HANDLE process, uint8_t *out, DWORD size, uint32_t *stage, uint32_t *error) {
    ULONGLONG deadline = GetTickCount64() + WSE_WAIT_MS;
    OVERLAPPED o = { .hEvent = event };
    DWORD got = 0;
    if (!ConnectNamedPipe(pipe, &o)) {
        DWORD e = GetLastError();
        if (e == ERROR_IO_PENDING) { if (!finish(pipe, &o, process, deadline, &got, stage, error)) return 0; }
        else if (e != ERROR_PIPE_CONNECTED) { *stage = WSE_NO_REPLY; *error = e; return 0; }
    }
    ULONG client = 0;
    if (!GetNamedPipeClientProcessId(pipe, &client) || client == 0 || client != GetProcessId(process)) { *stage = WSE_WRONG_PROCESS; return 0; }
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

// Blocks while Windows asks for consent and the disk answers. Never call it from the window's thread.
int32_t wse_read(uint32_t disk, uint8_t *out, size_t size, uint32_t *stage, uint32_t *error) {
    *stage = WSE_SETUP;
    *error = 0;
    memset(out, 0, size);
    wchar_t path[WSE_PATH], pipe_name[80], args[80];
    uint64_t id[2];
    if (size == 0 || size > 65536) { *error = ERROR_INVALID_PARAMETER; return 0; }
    if (!helper_path(path)) { *stage = WSE_MISSING; return 0; }
    if (BCryptGenRandom(NULL, (PUCHAR)id, sizeof(id), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) { *error = ERROR_GEN_FAILURE; return 0; }
    swprintf(pipe_name, 80, L"\\\\.\\pipe\\wilsoft-storage-%016llx%016llx", (unsigned long long)id[0], (unsigned long long)id[1]);
    swprintf(args, 80, L"1 %u %016llx%016llx", disk, (unsigned long long)id[0], (unsigned long long)id[1]);

    // Only administrators may connect, so ordinary programs of the same user cannot. 0x120196 is generic write
    // plus FILE_READ_ATTRIBUTES, which CreateFile always asks for as well.
    SECURITY_ATTRIBUTES sa = { .nLength = sizeof(sa) };
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;0x120196;;;BA)", SDDL_REVISION_1, &sa.lpSecurityDescriptor, NULL)) { *error = GetLastError(); return 0; }
    HANDLE pipe = CreateNamedPipeW(pipe_name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                   PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0, 4096, 0, &sa);
    if (pipe == INVALID_HANDLE_VALUE) *error = GetLastError();
    LocalFree(sa.lpSecurityDescriptor);
    if (pipe == INVALID_HANDLE_VALUE) return 0;
    HANDLE event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!event) { *error = GetLastError(); CloseHandle(pipe); return 0; }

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

    int32_t ok = 0;
    if (!started || !run.hProcess) {
        *stage = start_error == ERROR_CANCELLED ? WSE_DECLINED : WSE_NOT_STARTED;
        *error = start_error;
    } else {
        ok = receive(pipe, event, run.hProcess, out, (DWORD)size, stage, error);
        if (ok) *stage = WSE_OK; else memset(out, 0, size);
    }
    if (run.hProcess) CloseHandle(run.hProcess);
    CloseHandle(event);
    CloseHandle(pipe);
    return ok;
}
