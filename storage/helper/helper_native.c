// Wilsoft Storage Helper — the only code in this project that runs as administrator (C23)
//
// It does one of two things for one disk, sends the answer to the desktop program and exits:
// it reads the health pages (wsh_run), or it reads blocks and reports only errors and times (wsh_scan).
// Safety invariants:
// - The only inputs are a disk number, a 128-bit pipe identifier and the kind of scan. None can name a file or a command.
// - Only the four commands in `cdb_for` can be sent. None writes to a disk.
// - For health, the disk handle has read and write access, because Windows demands it for these commands.
//   It is used for DeviceIoControl only. WriteFile is called on the pipe only.
// - For a scan, the disk handle has read access only, so Windows refuses writes. Disk contents never leave this program.
// - Drive data is not interpreted here. Blood parses it in the unelevated program (storage/smart.blood).
// - A health reading ends after WSH_LIFETIME_MS whatever the disk does, and a scan when one read takes too long to
//   cancel or the desktop program closes the pipe, unless a driver holds the program.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <ntddscsi.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { WSH_LIFETIME_MS = 25000, WSH_COMMAND_SECONDS = 10, WSH_NOT_SENT = 0xFFFF };

// Exit codes.
enum { WSH_OK = 0, WSH_NO_PIPE = 10, WSH_NOT_DELIVERED = 11 };

// Keep in step with storage/smart.blood.
typedef struct {
    uint32_t magic, version, disk, open_error;
    struct { uint32_t win32, scsi_status; } command[4];
    uint32_t descriptor_bytes, geometry_bytes, reserved[2];
    uint8_t descriptor[1024], geometry[256];
    uint8_t page[3][512]; // identify, data, limits
    uint8_t sense[32];    // answer to the status command
} WshReply;
_Static_assert(offsetof(WshReply, command) == 16 && offsetof(WshReply, descriptor_bytes) == 48, "reply header");
_Static_assert(offsetof(WshReply, descriptor) == 64 && offsetof(WshReply, geometry) == 1088, "reply identity");
_Static_assert(offsetof(WshReply, page) == 1344 && offsetof(WshReply, sense) == 2880 && sizeof(WshReply) == 2912, "reply pages");

typedef struct {
    SCSI_PASS_THROUGH spt;
    ULONG align;
    UCHAR sense[32];
    UCHAR data[512];
} ScsiRequest;

enum { CMD_IDENTIFY, CMD_SMART_DATA, CMD_SMART_LIMITS, CMD_SMART_STATUS, CMD_COUNT };

// The complete command list: ATA PASS-THROUGH (16) around IDENTIFY DEVICE and three S.M.A.R.T. reads.
// The 12-byte form is never used: its code, A1h, means "blank" on optical drives.
static void cdb_for(int command, UCHAR c[16]) {
    memset(c, 0, 16);
    c[0] = 0x85;
    if (command == CMD_SMART_STATUS) {
        c[1] = 3 << 1; // no data
        c[2] = 0x20;   // return the registers
    } else {
        c[1] = 4 << 1; // data in
        c[2] = 0x0E;   // from the device, counted in blocks
        c[6] = 1;
    }
    if (command == CMD_IDENTIFY) { c[14] = 0xEC; return; }
    c[4] = command == CMD_SMART_DATA ? 0xD0 : command == CMD_SMART_LIMITS ? 0xD1 : 0xDA;
    c[8] = command == CMD_SMART_LIMITS ? 1 : 0;
    c[10] = 0x4F;
    c[12] = 0xC2;
    c[14] = 0xB0;
}

// Returns 0 when the device itself has trouble, so that nothing more is sent to it.
static int send_command(HANDLE disk, int command, WshReply *reply) {
    ScsiRequest r;
    memset(&r, 0, sizeof(r));
    int has_data = command != CMD_SMART_STATUS;
    r.spt.Length = sizeof(r.spt);
    r.spt.CdbLength = 16;
    r.spt.SenseInfoLength = sizeof(r.sense);
    r.spt.DataIn = has_data ? SCSI_IOCTL_DATA_IN : SCSI_IOCTL_DATA_UNSPECIFIED;
    r.spt.DataTransferLength = has_data ? sizeof(r.data) : 0;
    r.spt.TimeOutValue = WSH_COMMAND_SECONDS;
    r.spt.DataBufferOffset = offsetof(ScsiRequest, data);
    r.spt.SenseInfoOffset = offsetof(ScsiRequest, sense);
    cdb_for(command, r.spt.Cdb);
    DWORD got = 0;
    DWORD error = DeviceIoControl(disk, IOCTL_SCSI_PASS_THROUGH, &r, sizeof(r), &r, sizeof(r), &got, NULL) ? 0 : GetLastError();
    reply->command[command].win32 = error;
    reply->command[command].scsi_status = r.spt.ScsiStatus;
    if (error == 0 && has_data && r.spt.ScsiStatus == 0 && r.spt.DataTransferLength == sizeof(r.data)) memcpy(reply->page[command], r.data, sizeof(r.data));
    else if (error == 0 && has_data && r.spt.ScsiStatus == 0) reply->command[command].win32 = ERROR_BAD_LENGTH;
    if (error == 0 && !has_data) memcpy(reply->sense, r.sense, sizeof(reply->sense));
    return error == 0 || error == ERROR_INVALID_FUNCTION || error == ERROR_NOT_SUPPORTED || error == ERROR_INVALID_PARAMETER;
}

static void read_disk(uint32_t number, WshReply *reply) {
    wchar_t path[40];
    swprintf(path, 40, L"\\\\.\\PhysicalDrive%u", number);
    HANDLE disk = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (disk == INVALID_HANDLE_VALUE) { reply->open_error = GetLastError(); return; }
    STORAGE_PROPERTY_QUERY q = { .PropertyId = StorageDeviceProperty, .QueryType = PropertyStandardQuery };
    DWORD got = 0;
    _Alignas(8) uint8_t descriptor[sizeof(reply->descriptor)] = { 0 };
    if (!DeviceIoControl(disk, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), descriptor, sizeof(descriptor), &got, NULL)) {
        reply->open_error = GetLastError();
    } else {
        memcpy(reply->descriptor, descriptor, sizeof(descriptor));
        reply->descriptor_bytes = got;
        STORAGE_BUS_TYPE bus = ((STORAGE_DEVICE_DESCRIPTOR *)descriptor)->BusType;
        if (bus != BusTypeUsb && bus != BusTypeSata && bus != BusTypeAta) {
            reply->open_error = ERROR_NOT_SUPPORTED;
        } else {
            if (DeviceIoControl(disk, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, reply->geometry, sizeof(reply->geometry), &got, NULL)) reply->geometry_bytes = got;
            for (int c = 0; c < CMD_COUNT; c++) if (!send_command(disk, c, reply)) break;
        }
    }
    CloseHandle(disk);
}

static DWORD WINAPI end_of_life(LPVOID unused) {
    (void)unused;
    Sleep(WSH_LIFETIME_MS);
    TerminateProcess(GetCurrentProcess(), 12);
    return 0;
}

// The fixed local prefix keeps the path away from files and other computers, and identification level
// stops the other end acting as us.
static HANDLE open_pipe(uint64_t id_high, uint64_t id_low) {
    wchar_t name[80];
    swprintf(name, 80, L"\\\\.\\pipe\\wilsoft-storage-%016llx%016llx", (unsigned long long)id_high, (unsigned long long)id_low);
    return CreateFileW(name, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
}

uint32_t wsh_run(uint32_t disk, uint64_t id_high, uint64_t id_low) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    HANDLE timer = CreateThread(NULL, 0, end_of_life, NULL, 0, NULL);
    if (!timer) return WSH_NOT_DELIVERED;
    CloseHandle(timer);
    // The pipe comes first: without a waiting program, no disk is opened.
    HANDLE pipe = open_pipe(id_high, id_low);
    if (pipe == INVALID_HANDLE_VALUE) return WSH_NO_PIPE;
    WshReply reply;
    memset(&reply, 0, sizeof(reply));
    reply.magic = 0x31485357; // "WSH1"
    reply.version = 1;
    reply.disk = disk;
    for (int c = 0; c < CMD_COUNT; c++) reply.command[c].win32 = WSH_NOT_SENT;
    read_disk(disk, &reply);
    DWORD sent = 0;
    BOOL ok = WriteFile(pipe, &reply, sizeof(reply), &sent, NULL) && sent == sizeof(reply);
    // Waits until the reply is read, so that the other end can still check which process sent it.
    if (ok) FlushFileBuffers(pipe);
    CloseHandle(pipe);
    return ok ? WSH_OK : WSH_NOT_DELIVERED;
}

// ---- Surface scan ----
enum { WSH_BLOCK = 1048576, WSH_QUICK_BLOCKS = 4096, WSH_READ_MS = 10000, WSH_CANCEL_MS = 5000 };

// Keep both in step with storage/scan.blood.
typedef struct {
    uint32_t magic, version, disk, open_error, descriptor_bytes, geometry_bytes, full, reserved;
    uint8_t descriptor[1024], geometry[256];
} WshScanHeader;
_Static_assert(offsetof(WshScanHeader, descriptor) == 32 && offsetof(WshScanHeader, geometry) == 1056 && sizeof(WshScanHeader) == 1312, "scan header");
typedef struct {
    uint64_t step, offset;
    uint32_t length, win32, micros, reserved;
} WshScanRecord;
_Static_assert(offsetof(WshScanRecord, length) == 16 && offsetof(WshScanRecord, micros) == 24 && sizeof(WshScanRecord) == 32, "scan record");

// Waits for a request on the scan handle and returns its Windows error. Sets `stuck` when the request
// could not even be cancelled: its memory then still belongs to the driver, so the caller must end the program.
static DWORD settle(HANDLE disk, OVERLAPPED *o, BOOL started, DWORD *got, int *stuck) {
    *got = 0;
    if (!started) {
        DWORD e = GetLastError();
        if (e != ERROR_IO_PENDING) return e;
    }
    if (WaitForSingleObject(o->hEvent, WSH_READ_MS) != WAIT_OBJECT_0) {
        CancelIoEx(disk, o);
        if (WaitForSingleObject(o->hEvent, WSH_CANCEL_MS) != WAIT_OBJECT_0) { *stuck = 1; return ERROR_TIMEOUT; }
    }
    return GetOverlappedResult(disk, o, got, FALSE) ? 0 : GetLastError();
}

// Static, because a stuck request may still write to them while the program ends.
static _Alignas(8) uint8_t scan_reply[1024];
static STORAGE_PROPERTY_QUERY scan_query = { .PropertyId = StorageDeviceProperty, .QueryType = PropertyStandardQuery };
static OVERLAPPED scan_io;

static HANDLE scan_open(uint32_t number, HANDLE event, WshScanHeader *header, int *stuck) {
    wchar_t path[40];
    swprintf(path, 40, L"\\\\.\\PhysicalDrive%u", number);
    HANDLE disk = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING | FILE_FLAG_OVERLAPPED, NULL);
    if (disk == INVALID_HANDLE_VALUE) { header->open_error = GetLastError(); return NULL; }
    DWORD got = 0;
    scan_io = (OVERLAPPED){ .hEvent = event };
    BOOL ok = DeviceIoControl(disk, IOCTL_STORAGE_QUERY_PROPERTY, &scan_query, sizeof(scan_query), scan_reply, sizeof(header->descriptor), NULL, &scan_io);
    header->open_error = settle(disk, &scan_io, ok, &got, stuck);
    if (header->open_error == 0) {
        memcpy(header->descriptor, scan_reply, sizeof(header->descriptor));
        header->descriptor_bytes = got;
        scan_io = (OVERLAPPED){ .hEvent = event };
        ok = DeviceIoControl(disk, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, scan_reply, sizeof(header->geometry), NULL, &scan_io);
        header->open_error = settle(disk, &scan_io, ok, &got, stuck);
    }
    if (header->open_error == 0) {
        memcpy(header->geometry, scan_reply, sizeof(header->geometry));
        header->geometry_bytes = got;
        return disk;
    }
    if (!*stuck) CloseHandle(disk);
    return NULL;
}

static int send_all(HANDLE pipe, const void *data, DWORD size) {
    DWORD sent = 0;
    return WriteFile(pipe, data, size, &sent, NULL) && sent == size;
}

// Reads each planned block once. Ends at the last block, or as soon as the pipe is closed: that is how a scan is cancelled.
// The desktop program makes the same plan and decides when to stop after problems (`plan_scan` in storage/scan.blood).
static uint32_t scan_blocks(HANDLE disk, HANDLE pipe, HANDLE event, uint8_t *block, uint64_t capacity, uint32_t sector, uint32_t full, int *stuck) {
    if (sector < 512 || sector > WSH_BLOCK || WSH_BLOCK % sector || capacity == 0 || capacity % sector || capacity >> 63) return WSH_OK;
    uint64_t total = (capacity - 1) / WSH_BLOCK + 1;
    uint64_t count = !full && total > WSH_QUICK_BLOCKS ? WSH_QUICK_BLOCKS : total;
    LARGE_INTEGER rate, from, to;
    QueryPerformanceFrequency(&rate);
    for (uint64_t i = 0; i < count && !*stuck; i++) {
        uint64_t offset = (count == total ? i : i * (total - 1) / (count - 1)) * WSH_BLOCK;
        uint64_t rest = capacity - offset;
        DWORD length = rest < WSH_BLOCK ? (DWORD)rest : WSH_BLOCK, got = 0;
        scan_io = (OVERLAPPED){ .hEvent = event, .Offset = (DWORD)offset, .OffsetHigh = (DWORD)(offset >> 32) };
        QueryPerformanceCounter(&from);
        BOOL ok = ReadFile(disk, block, length, NULL, &scan_io);
        DWORD error = settle(disk, &scan_io, ok, &got, stuck);
        QueryPerformanceCounter(&to);
        if (error == 0 && got != length) error = ERROR_HANDLE_EOF;
        WshScanRecord r = { .step = i, .offset = offset, .length = length, .win32 = error, .micros = (uint32_t)((to.QuadPart - from.QuadPart) * 1000000 / rate.QuadPart) };
        if (!send_all(pipe, &r, sizeof(r))) return WSH_NOT_DELIVERED;
    }
    return WSH_OK;
}

uint32_t wsh_scan(uint32_t number, uint32_t full, uint64_t id_high, uint64_t id_low) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    HANDLE pipe = open_pipe(id_high, id_low);
    if (pipe == INVALID_HANDLE_VALUE) return WSH_NO_PIPE;
    HANDLE event = CreateEventW(NULL, TRUE, FALSE, NULL);
    uint8_t *block = VirtualAlloc(NULL, WSH_BLOCK, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!event || !block) return WSH_NOT_DELIVERED;
    WshScanHeader header;
    memset(&header, 0, sizeof(header));
    header.magic = 0x32485357; // "WSH2"
    header.version = 2;
    header.disk = number;
    header.full = full ? 1 : 0;
    int stuck = 0;
    HANDLE disk = scan_open(number, event, &header, &stuck);
    uint32_t code = send_all(pipe, &header, sizeof(header)) ? WSH_OK : WSH_NOT_DELIVERED;
    if (code == WSH_OK && disk) {
        uint64_t capacity;
        uint32_t sector;
        memcpy(&sector, header.geometry + offsetof(DISK_GEOMETRY_EX, Geometry.BytesPerSector), sizeof(sector));
        memcpy(&capacity, header.geometry + offsetof(DISK_GEOMETRY_EX, DiskSize), sizeof(capacity));
        code = scan_blocks(disk, pipe, event, block, capacity, sector, full, &stuck);
    }
    // Waits until everything is read, so that the other end can still check which process sent it.
    if (code == WSH_OK) FlushFileBuffers(pipe);
    CloseHandle(pipe);
    if (stuck) TerminateProcess(GetCurrentProcess(), 12);
    if (disk) CloseHandle(disk);
    VirtualFree(block, 0, MEM_RELEASE);
    CloseHandle(event);
    return code;
}
