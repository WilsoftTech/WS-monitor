// Wilsoft Storage Helper — the only code in this project that runs as administrator (C23)
//
// It reads the health pages of one disk, sends them to the desktop program and exits.
// Safety invariants:
// - The only inputs are a disk number and a 128-bit pipe identifier. Neither can name a file or a command.
// - Only the four commands in `cdb_for` can be sent. None writes to a disk.
// - The disk handle has read and write access, because Windows demands it for these commands.
//   It is used for DeviceIoControl only. WriteFile is called once, on the pipe.
// - Drive data is not interpreted here. Blood parses it in the unelevated program (storage/smart.blood).
// - The program ends after WSH_LIFETIME_MS whatever the disk does, unless a driver holds it.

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

uint32_t wsh_run(uint32_t disk, uint64_t id_high, uint64_t id_low) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    HANDLE timer = CreateThread(NULL, 0, end_of_life, NULL, 0, NULL);
    if (!timer) return WSH_NOT_DELIVERED;
    CloseHandle(timer);
    // The pipe comes first: without a waiting program, no disk is opened. The fixed local prefix keeps
    // the path away from files and other computers, and identification level stops the other end acting as us.
    wchar_t name[80];
    swprintf(name, 80, L"\\\\.\\pipe\\wilsoft-storage-%016llx%016llx", (unsigned long long)id_high, (unsigned long long)id_low);
    HANDLE pipe = CreateFileW(name, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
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
