// Wilsoft Storage Intelligence — Class A (read-only) device bridge (C23)
//
// Division of labour: this file opens devices, sends one of a FIXED list of queries and returns the
// raw reply. Every byte of every reply is parsed in Blood (storage/*.blood) under test.
//
// Safety invariants:
// - Devices are opened with a desired access of 0. Windows then refuses data reads, data writes and
//   every control code that needs read or write access, whatever this code asks for.
// - Callers choose an operation number, never a control code. Unknown numbers are rejected.
// - Replies never exceed the capacity the caller passes, and no caller pointer is kept.
// - The Win32 error is captured immediately after the call that failed.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h> // must come first: it makes the headers below define their GUIDs
#include <winioctl.h>
#include <setupapi.h>
#include <usbiodef.h>
#include <usbioctl.h>
#include <nvme.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The offsets Blood parses, checked against the official SDK headers at compile time.
#define AT(type, field, offset) _Static_assert(offsetof(type, field) == (offset), #type "." #field)
AT(STORAGE_DEVICE_DESCRIPTOR, RemovableMedia, 10);
AT(STORAGE_DEVICE_DESCRIPTOR, VendorIdOffset, 12);
AT(STORAGE_DEVICE_DESCRIPTOR, SerialNumberOffset, 24);
AT(STORAGE_DEVICE_DESCRIPTOR, BusType, 28);
AT(DEVICE_SEEK_PENALTY_DESCRIPTOR, IncursSeekPenalty, 8);
AT(STORAGE_ACCESS_ALIGNMENT_DESCRIPTOR, BytesPerLogicalSector, 16);
AT(STORAGE_ACCESS_ALIGNMENT_DESCRIPTOR, BytesPerPhysicalSector, 20);
AT(STORAGE_TEMPERATURE_DATA_DESCRIPTOR, CriticalTemperature, 8);
AT(STORAGE_TEMPERATURE_DATA_DESCRIPTOR, WarningTemperature, 10);
AT(STORAGE_TEMPERATURE_DATA_DESCRIPTOR, InfoCount, 12);
AT(STORAGE_TEMPERATURE_DATA_DESCRIPTOR, TemperatureInfo, 24);
AT(STORAGE_TEMPERATURE_INFO, Temperature, 2);
_Static_assert(sizeof(STORAGE_TEMPERATURE_INFO) == 16, "temperature entry");
AT(STORAGE_DEVICE_NUMBER, DeviceNumber, 4);
AT(STORAGE_DEVICE_NUMBER, PartitionNumber, 8);
AT(DISK_GEOMETRY_EX, Geometry.BytesPerSector, 20);
AT(DISK_GEOMETRY_EX, DiskSize, 24);
AT(DRIVE_LAYOUT_INFORMATION_EX, PartitionCount, 4);
AT(DRIVE_LAYOUT_INFORMATION_EX, PartitionEntry, 48);
AT(PARTITION_INFORMATION_EX, StartingOffset, 8);
AT(PARTITION_INFORMATION_EX, PartitionLength, 16);
AT(PARTITION_INFORMATION_EX, PartitionNumber, 24);
AT(PARTITION_INFORMATION_EX, Mbr.PartitionType, 32);
AT(PARTITION_INFORMATION_EX, Gpt.PartitionType, 32);
AT(PARTITION_INFORMATION_EX, Gpt.Name, 72);
_Static_assert(sizeof(PARTITION_INFORMATION_EX) == 144, "partition entry");
AT(VOLUME_DISK_EXTENTS, Extents, 8);
AT(DISK_EXTENT, StartingOffset, 8);
AT(DISK_EXTENT, ExtentLength, 16);
_Static_assert(sizeof(DISK_EXTENT) == 24, "extent entry");
AT(STORAGE_PREDICT_FAILURE, VendorSpecific, 4);
AT(STORAGE_PROPERTY_QUERY, AdditionalParameters, 8);
AT(STORAGE_PROTOCOL_DATA_DESCRIPTOR, ProtocolSpecificData, 8);
AT(STORAGE_PROTOCOL_SPECIFIC_DATA, ProtocolDataOffset, 16);
AT(STORAGE_PROTOCOL_SPECIFIC_DATA, ProtocolDataLength, 20);
_Static_assert(sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA) == 40, "protocol data");
_Static_assert(sizeof(NVME_HEALTH_INFO_LOG) == 512, "health log");
AT(NVME_HEALTH_INFO_LOG, Temperature, 1);
AT(NVME_HEALTH_INFO_LOG, PercentageUsed, 5);
AT(NVME_HEALTH_INFO_LOG, DataUnitRead, 32);
AT(NVME_HEALTH_INFO_LOG, DataUnitWritten, 48);
AT(NVME_HEALTH_INFO_LOG, HostReadCommands, 64);
AT(NVME_HEALTH_INFO_LOG, HostWrittenCommands, 80);
AT(NVME_HEALTH_INFO_LOG, ControllerBusyTime, 96);
AT(NVME_HEALTH_INFO_LOG, PowerCycle, 112);
AT(NVME_HEALTH_INFO_LOG, PowerOnHours, 128);
AT(NVME_HEALTH_INFO_LOG, UnsafeShutdowns, 144);
AT(NVME_HEALTH_INFO_LOG, MediaErrors, 160);
AT(NVME_HEALTH_INFO_LOG, ErrorInfoLogEntryCount, 176);
AT(NVME_HEALTH_INFO_LOG, WarningCompositeTemperatureTime, 192);
AT(NVME_HEALTH_INFO_LOG, CriticalCompositeTemperatureTime, 196);
AT(NVME_HEALTH_INFO_LOG, TemperatureSensor1, 200);
_Static_assert(sizeof(NVME_IDENTIFY_CONTROLLER_DATA) == 4096, "identify controller");
AT(NVME_IDENTIFY_CONTROLLER_DATA, SN, 4);
AT(NVME_IDENTIFY_CONTROLLER_DATA, MN, 24);
AT(NVME_IDENTIFY_CONTROLLER_DATA, FR, 64);
AT(NVME_IDENTIFY_CONTROLLER_DATA, VER, 80);
AT(NVME_IDENTIFY_CONTROLLER_DATA, WCTEMP, 266);
AT(NVME_IDENTIFY_CONTROLLER_DATA, CCTEMP, 268);
AT(NVME_IDENTIFY_CONTROLLER_DATA, TNVMCAP, 280);
AT(NVME_IDENTIFY_CONTROLLER_DATA, NN, 516);
_Static_assert(sizeof(NVME_IDENTIFY_NAMESPACE_DATA) == 4096, "identify namespace");
AT(NVME_IDENTIFY_NAMESPACE_DATA, NCAP, 8);
AT(NVME_IDENTIFY_NAMESPACE_DATA, NUSE, 16);
AT(NVME_IDENTIFY_NAMESPACE_DATA, NLBAF, 25);
AT(NVME_IDENTIFY_NAMESPACE_DATA, FLBAS, 26);
AT(NVME_IDENTIFY_NAMESPACE_DATA, LBAF, 128);
_Static_assert(sizeof(USB_DEVICE_DESCRIPTOR) == 18, "usb descriptor");
AT(USB_NODE_INFORMATION, u.HubInformation.HubDescriptor.bNumberOfPorts, 6);
AT(USB_NODE_CONNECTION_INFORMATION_EX, DeviceDescriptor, 4);
AT(USB_NODE_CONNECTION_INFORMATION_EX, Speed, 23);
AT(USB_NODE_CONNECTION_INFORMATION_EX, DeviceIsHub, 24);
AT(USB_NODE_CONNECTION_INFORMATION_EX, ConnectionStatus, 31);
AT(USB_NODE_CONNECTION_INFORMATION_EX_V2, Flags, 12);

enum { WST_PATH_UNITS = 512, WST_REPLY_MAX = 65536 };

// Operation numbers. Keep in step with `DeviceQuery.code` in device.blood.
enum {
    OP_DEVICE = 1, OP_SEEK_PENALTY = 2, OP_ALIGNMENT = 3, OP_TEMPERATURE = 4,
    OP_NVME_HEALTH = 5, OP_NVME_CONTROLLER = 6, OP_NVME_NAMESPACE = 7,
    OP_DEVICE_NUMBER = 8, OP_GEOMETRY = 9, OP_LAYOUT = 10, OP_PREDICT_FAILURE = 11,
    OP_VOLUME_EXTENTS = 12, OP_USB_HUB = 13, OP_USB_PORT = 14, OP_USB_PORT_V2 = 15,
};

// Lists device interface paths: kind 1 disks, 2 volumes, 3 USB hubs. `paths` holds fixed slots of
// WST_PATH_UNITS UTF-16 units, each NUL-terminated. `total` counts all devices, even those that did not fit.
int32_t wst_enumerate(uint32_t kind, uint16_t *paths, uint32_t slots, uint32_t *count, uint32_t *total, uint32_t *error) {
    *count = 0;
    *total = 0;
    *error = 0;
    const GUID *guid = kind == 1 ? &GUID_DEVINTERFACE_DISK
                     : kind == 2 ? &GUID_DEVINTERFACE_VOLUME
                     : kind == 3 ? &GUID_DEVINTERFACE_USB_HUB : NULL;
    if (!guid) { *error = ERROR_INVALID_PARAMETER; return 0; }

    HDEVINFO set = SetupDiGetClassDevsW(guid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) { *error = GetLastError(); return 0; }

    union {
        SP_DEVICE_INTERFACE_DETAIL_DATA_W detail;
        uint8_t bytes[offsetof(SP_DEVICE_INTERFACE_DETAIL_DATA_W, DevicePath) + WST_PATH_UNITS * sizeof(wchar_t)];
    } buf;
    SP_DEVICE_INTERFACE_DATA item = { .cbSize = sizeof(item) };
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, NULL, guid, i, &item); i++) {
        (*total)++;
        if (*count >= slots) continue;
        memset(&buf, 0, sizeof(buf));
        buf.detail.cbSize = sizeof(buf.detail);
        // Fails, rather than truncates, when a path does not fit: the gap shows in `total`.
        if (!SetupDiGetDeviceInterfaceDetailW(set, &item, &buf.detail, sizeof(buf), NULL, NULL)) continue;
        uint16_t *slot = paths + (size_t)*count * WST_PATH_UNITS;
        memcpy(slot, buf.detail.DevicePath, WST_PATH_UNITS * sizeof(wchar_t));
        slot[WST_PATH_UNITS - 1] = 0;
        (*count)++;
    }
    DWORD end = GetLastError();
    SetupDiDestroyDeviceInfoList(set);
    if (end != ERROR_NO_MORE_ITEMS) { *error = end; return 0; }
    return 1;
}

// Opens a device for metadata queries only. Returns 0 on failure.
uint64_t wst_open(const uint16_t *path, size_t units, uint32_t *error) {
    *error = 0;
    if (units == 0 || units > WST_PATH_UNITS || path[units - 1] != 0) { *error = ERROR_INVALID_PARAMETER; return 0; }
    HANDLE h = CreateFileW((const wchar_t *)path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { *error = GetLastError(); return 0; }
    return (uint64_t)(uintptr_t)h;
}

void wst_close(uint64_t handle) {
    if (handle) CloseHandle((HANDLE)(uintptr_t)handle);
}

static int32_t run(HANDLE h, DWORD code, void *in, DWORD in_len, uint8_t *out, size_t cap, uint32_t *got, uint32_t *error) {
    DWORD returned = 0;
    DWORD limit = cap > WST_REPLY_MAX ? WST_REPLY_MAX : (DWORD)cap;
    if (!DeviceIoControl(h, code, in, in_len, out, limit, &returned, NULL)) { *error = GetLastError(); return 0; }
    *got = returned > limit ? limit : returned;
    return 1;
}

static int32_t property(HANDLE h, STORAGE_PROPERTY_ID id, uint8_t *out, size_t cap, uint32_t *got, uint32_t *error) {
    STORAGE_PROPERTY_QUERY q = { .PropertyId = id, .QueryType = PropertyStandardQuery };
    return run(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), out, cap, got, error);
}

static int32_t nvme(HANDLE h, STORAGE_PROPERTY_ID id, DWORD type, DWORD value, DWORD sub, DWORD length,
                    uint8_t *out, size_t cap, uint32_t *got, uint32_t *error) {
    union {
        STORAGE_PROPERTY_QUERY query;
        uint8_t bytes[offsetof(STORAGE_PROPERTY_QUERY, AdditionalParameters) + sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA)];
    } in;
    memset(&in, 0, sizeof(in));
    in.query.PropertyId = id;
    in.query.QueryType = PropertyStandardQuery;
    STORAGE_PROTOCOL_SPECIFIC_DATA p = {
        .ProtocolType = ProtocolTypeNvme, .DataType = type,
        .ProtocolDataRequestValue = value, .ProtocolDataRequestSubValue = sub,
        .ProtocolDataOffset = sizeof(p), .ProtocolDataLength = length,
    };
    memcpy(in.bytes + offsetof(STORAGE_PROPERTY_QUERY, AdditionalParameters), &p, sizeof(p));
    return run(h, IOCTL_STORAGE_QUERY_PROPERTY, &in, sizeof(in), out, cap, got, error);
}

// Sends one allowlisted read-only query. `arg` is the USB port or the NVMe namespace, otherwise ignored.
int32_t wst_query(uint64_t handle, uint32_t op, uint32_t arg, uint8_t *out, size_t cap, uint32_t *got, uint32_t *error) {
    *got = 0;
    *error = 0;
    memset(out, 0, cap);
    if (!handle) { *error = ERROR_INVALID_HANDLE; return 0; }
    HANDLE h = (HANDLE)(uintptr_t)handle;
    switch (op) {
    case OP_DEVICE:          return property(h, StorageDeviceProperty, out, cap, got, error);
    case OP_SEEK_PENALTY:    return property(h, StorageDeviceSeekPenaltyProperty, out, cap, got, error);
    case OP_ALIGNMENT:       return property(h, StorageAccessAlignmentProperty, out, cap, got, error);
    case OP_TEMPERATURE:     return property(h, StorageDeviceTemperatureProperty, out, cap, got, error);
    case OP_NVME_HEALTH:     return nvme(h, StorageAdapterProtocolSpecificProperty, NVMeDataTypeLogPage, NVME_LOG_PAGE_HEALTH_INFO, 0, 512, out, cap, got, error);
    case OP_NVME_CONTROLLER: return nvme(h, StorageAdapterProtocolSpecificProperty, NVMeDataTypeIdentify, NVME_IDENTIFY_CNS_CONTROLLER, 0, 4096, out, cap, got, error);
    case OP_NVME_NAMESPACE:  return nvme(h, StorageDeviceProtocolSpecificProperty, NVMeDataTypeIdentify, NVME_IDENTIFY_CNS_SPECIFIC_NAMESPACE, arg, 4096, out, cap, got, error);
    case OP_DEVICE_NUMBER:   return run(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, out, cap, got, error);
    case OP_GEOMETRY:        return run(h, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, out, cap, got, error);
    case OP_LAYOUT:          return run(h, IOCTL_DISK_GET_DRIVE_LAYOUT_EX, NULL, 0, out, cap, got, error);
    case OP_PREDICT_FAILURE: return run(h, IOCTL_STORAGE_PREDICT_FAILURE, NULL, 0, out, cap, got, error);
    case OP_VOLUME_EXTENTS:  return run(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0, out, cap, got, error);
    case OP_USB_HUB: {
        USB_NODE_INFORMATION in = { .NodeType = UsbHub };
        return run(h, IOCTL_USB_GET_NODE_INFORMATION, &in, sizeof(in), out, cap, got, error);
    }
    case OP_USB_PORT: {
        USB_NODE_CONNECTION_INFORMATION_EX in = { .ConnectionIndex = arg };
        return run(h, IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX, &in, sizeof(in), out, cap, got, error);
    }
    case OP_USB_PORT_V2: {
        USB_NODE_CONNECTION_INFORMATION_EX_V2 in = { .ConnectionIndex = arg, .Length = sizeof(in) };
        in.SupportedUsbProtocols.Usb300 = 1;
        return run(h, IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX_V2, &in, sizeof(in), out, cap, got, error);
    }
    default:
        *error = ERROR_NOT_SUPPORTED;
        return 0;
    }
}
