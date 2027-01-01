// Wilsoft Storage Intelligence — Class A (read-only) device bridge (C23)
//
// Division of labour: this file opens devices, sends one of a FIXED list of queries and returns the
// raw reply. Every byte of every reply is parsed in Blood (storage/*.blood) under test.
//
// Safety invariants:
// - Devices are opened with a desired access of 0. Windows then refuses data reads, data writes and
//   every control code that needs read or write access, whatever this code asks for.
// - The only state kept between calls is the device watch: one counter and its registrations.
// - Callers choose an operation number, never a control code. Unknown numbers are rejected.
// - Replies never exceed the capacity the caller passes, and no caller pointer is kept.
// - The Win32 error is captured immediately after the call that failed.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h> // must come first: it makes the headers below define their GUIDs
#include <winioctl.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devpkey.h>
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
_Static_assert(sizeof(NVME_ERROR_INFO_LOG) == 64, "error log entry");
AT(NVME_ERROR_INFO_LOG, SQID, 8);
AT(NVME_ERROR_INFO_LOG, Status, 12);
AT(NVME_ERROR_INFO_LOG, Lba, 16);
_Static_assert(sizeof(NVME_IDENTIFY_CONTROLLER_DATA) == 4096, "identify controller");
AT(NVME_IDENTIFY_CONTROLLER_DATA, SN, 4);
AT(NVME_IDENTIFY_CONTROLLER_DATA, MN, 24);
AT(NVME_IDENTIFY_CONTROLLER_DATA, FR, 64);
AT(NVME_IDENTIFY_CONTROLLER_DATA, VER, 80);
AT(NVME_IDENTIFY_CONTROLLER_DATA, ELPE, 262);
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
AT(SENDCMDINPARAMS, irDriveRegs, 4);
AT(SENDCMDOUTPARAMS, DriverStatus, 4);
AT(SENDCMDOUTPARAMS, bBuffer, 16);

enum { WST_PATH_UNITS = 512, WST_REPLY_MAX = 65536, WST_ERROR_ENTRIES_MAX = 64 };

// Operation numbers. Keep in step with `DeviceQuery.code` in device.blood.
enum {
    OP_DEVICE = 1, OP_SEEK_PENALTY = 2, OP_ALIGNMENT = 3, OP_TEMPERATURE = 4,
    OP_NVME_HEALTH = 5, OP_NVME_CONTROLLER = 6, OP_NVME_NAMESPACE = 7,
    OP_DEVICE_NUMBER = 8, OP_GEOMETRY = 9, OP_LAYOUT = 10, OP_PREDICT_FAILURE = 11,
    OP_VOLUME_EXTENTS = 12, OP_USB_HUB = 13, OP_USB_PORT = 14, OP_USB_PORT_V2 = 15,
    OP_ATA_SMART_DATA = 16, OP_ATA_SMART_THRESHOLDS = 17, OP_NVME_ERRORS = 18,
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

// Reads one 512-byte S.M.A.R.T. page. Callers below pass only READ_ATTRIBUTES or READ_THRESHOLDS. The older
// SMART_RCV_DRIVE_DATA needs read and write access; this one needs none, so the handle stays powerless.
static int32_t ata_smart(HANDLE h, BYTE page, uint8_t *out, size_t cap, uint32_t *got, uint32_t *error) {
    SENDCMDINPARAMS in = { .cBufferSize = READ_ATTRIBUTE_BUFFER_SIZE, .irDriveRegs = {
        .bFeaturesReg = page, .bSectorCountReg = 1, .bSectorNumberReg = 1,
        .bCylLowReg = SMART_CYL_LOW, .bCylHighReg = SMART_CYL_HI, .bDriveHeadReg = 0xA0, .bCommandReg = SMART_CMD } };
    return run(h, SMART_RCV_DRIVE_DATA_EX, &in, sizeof(in), out, cap, got, error);
}

// Sends one allowlisted read-only query. `arg` is the USB port, the NVMe namespace or the
// number of NVMe error entries, otherwise ignored.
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
    case OP_ATA_SMART_DATA:       return ata_smart(h, READ_ATTRIBUTES, out, cap, got, error);
    case OP_ATA_SMART_THRESHOLDS: return ata_smart(h, READ_THRESHOLDS, out, cap, got, error);
    case OP_NVME_ERRORS: {
        if (arg == 0 || arg > WST_ERROR_ENTRIES_MAX) { *error = ERROR_INVALID_PARAMETER; return 0; }
        return nvme(h, StorageAdapterProtocolSpecificProperty, NVMeDataTypeLogPage, NVME_LOG_PAGE_ERROR_INFO, 0, arg * (DWORD)sizeof(NVME_ERROR_INFO_LOG), out, cap, got, error);
    }
    default:
        *error = ERROR_NOT_SUPPORTED;
        return 0;
    }
}

// Whether Windows has the device powered. Asks the power manager and sends the device nothing, so a
// sleeping disk stays asleep. `on` is meaningful only on success.
int32_t wst_power(uint64_t handle, uint32_t *on, uint32_t *error) {
    *on = *error = 0;
    if (!handle) { *error = ERROR_INVALID_HANDLE; return 0; }
    BOOL powered = FALSE;
    if (!GetDevicePowerState((HANDLE)(uintptr_t)handle, &powered)) { *error = GetLastError(); return 0; }
    *on = powered ? 1 : 0;
    return 1;
}

// ---- Volume names and mounts ----
enum { WST_LABEL_UNITS = 64, WST_MOUNT_UNITS = 1024 };

static int path_ok(const uint16_t *path, size_t units) {
    return units > 0 && units <= WST_PATH_UNITS && path[units - 1] == 0;
}

// Reads the label, filesystem name and mount paths of a volume, given its device interface path.
// `text` receives three fixed regions: label, filesystem, then a double-NUL-terminated mount list.
// A volume whose filesystem cannot be read still succeeds: `fs_error` says why.
int32_t wst_volume(const uint16_t *path, size_t units, uint16_t *text, size_t text_units,
                   uint32_t *flags, uint32_t *fs_error, uint32_t *error) {
    *flags = *fs_error = *error = 0;
    memset(text, 0, text_units * sizeof(*text));
    if (!path_ok(path, units) || text_units != 2 * WST_LABEL_UNITS + WST_MOUNT_UNITS) { *error = ERROR_INVALID_PARAMETER; return 0; }
    wchar_t device[WST_PATH_UNITS + 1], name[64];
    memcpy(device, path, (units - 1) * sizeof(wchar_t));
    device[units - 1] = L'\\';
    device[units] = 0;
    DWORD old = 0;
    BOOL mode_set = SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &old);
    int32_t ok = 0;
    if (!GetVolumeNameForVolumeMountPointW(device, name, 64)) {
        *error = GetLastError();
    } else {
        DWORD used = 0, fs_flags = 0;
        wchar_t *mounts = (wchar_t *)text + 2 * WST_LABEL_UNITS;
        if (GetVolumePathNamesForVolumeNameW(name, mounts, WST_MOUNT_UNITS, &used)) {
            ok = 1;
            if (GetVolumeInformationW(name, (wchar_t *)text, WST_LABEL_UNITS, NULL, NULL, &fs_flags, (wchar_t *)text + WST_LABEL_UNITS, WST_LABEL_UNITS)) *flags = fs_flags;
            else *fs_error = GetLastError();
        } else {
            *error = GetLastError();
        }
    }
    if (mode_set) SetThreadErrorMode(old, NULL);
    return ok;
}

// ---- Disk to USB port ----
// Climbs from a disk to the nearest device whose parent is a USB hub. `port` stays 0 when there is none.
int32_t wst_usb_location(const uint16_t *path, size_t units, uint16_t *hub, size_t hub_units, uint32_t *port, uint32_t *error) {
    *port = *error = 0;
    memset(hub, 0, hub_units * sizeof(*hub));
    if (!path_ok(path, units) || hub_units != WST_PATH_UNITS) { *error = ERROR_INVALID_PARAMETER; return 0; }
    wchar_t id[MAX_DEVICE_ID_LEN];
    ULONG size = sizeof(id);
    DEVPROPTYPE type = 0;
    DEVINST node = 0;
    CONFIGRET cr = CM_Get_Device_Interface_PropertyW((const wchar_t *)path, &DEVPKEY_Device_InstanceId, &type, (PBYTE)id, &size, 0);
    if (cr == CR_SUCCESS) cr = type == DEVPROP_TYPE_STRING ? CM_Locate_DevNodeW(&node, id, CM_LOCATE_DEVNODE_NORMAL) : CR_WRONG_TYPE;
    if (cr != CR_SUCCESS) { *error = CM_MapCrToWin32Err(cr, ERROR_GEN_FAILURE); return 0; }
    for (int depth = 0; depth < 8; depth++) {
        DEVINST parent = 0;
        if (CM_Get_Parent(&parent, node, 0) != CR_SUCCESS) return 1; // the root: not behind a hub
        cr = CM_Get_Device_IDW(parent, id, MAX_DEVICE_ID_LEN, 0);
        if (cr == CR_SUCCESS) {
            GUID guid = GUID_DEVINTERFACE_USB_HUB;
            cr = CM_Get_Device_Interface_ListW(&guid, id, (wchar_t *)hub, (ULONG)hub_units, CM_GET_DEVICE_INTERFACE_LIST_PRESENT);
        }
        if (cr != CR_SUCCESS) { *error = CM_MapCrToWin32Err(cr, ERROR_GEN_FAILURE); return 0; }
        if (hub[0]) {
            ULONG address = 0;
            size = sizeof(address);
            cr = CM_Get_DevNode_PropertyW(node, &DEVPKEY_Device_Address, &type, (PBYTE)&address, &size, 0);
            if (cr == CR_SUCCESS && type != DEVPROP_TYPE_UINT32) cr = CR_WRONG_TYPE;
            if (cr != CR_SUCCESS) { *error = CM_MapCrToWin32Err(cr, ERROR_GEN_FAILURE); return 0; }
            *port = address;
            return 1;
        }
        node = parent;
    }
    return 1;
}

// ---- Device arrival and removal ----
// Windows calls back on its own thread. The callback only counts; Blood polls the count and looks
// again at every device, so no event data and no pointer ever crosses over.
static volatile LONG64 wst_events;
static SRWLOCK wst_watch_lock = SRWLOCK_INIT;
static HCMNOTIFICATION wst_watches[2];

static DWORD CALLBACK on_device_event(HCMNOTIFICATION h, PVOID ctx, CM_NOTIFY_ACTION action, PCM_NOTIFY_EVENT_DATA data, DWORD size) {
    (void)h; (void)ctx; (void)action; (void)data; (void)size;
    InterlockedIncrement64(&wst_events);
    return ERROR_SUCCESS;
}

// Unregistering waits for callbacks in progress. The callback takes no lock, so this cannot deadlock.
static void drop_watches(void) {
    for (int i = 0; i < 2; i++) {
        if (wst_watches[i]) CM_Unregister_Notification(wst_watches[i]);
        wst_watches[i] = NULL;
    }
}

// Starting twice is harmless. There is one watch per process.
int32_t wst_watch_start(uint32_t *error) {
    *error = 0;
    const GUID *classes[2] = { &GUID_DEVINTERFACE_DISK, &GUID_DEVINTERFACE_VOLUME };
    AcquireSRWLockExclusive(&wst_watch_lock);
    for (int i = 0; i < 2 && *error == 0; i++) {
        if (wst_watches[i]) continue;
        CM_NOTIFY_FILTER filter = { .cbSize = sizeof(filter), .FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE };
        filter.u.DeviceInterface.ClassGuid = *classes[i];
        CONFIGRET cr = CM_Register_Notification(&filter, NULL, on_device_event, &wst_watches[i]);
        if (cr != CR_SUCCESS) { wst_watches[i] = NULL; *error = CM_MapCrToWin32Err(cr, ERROR_GEN_FAILURE); }
    }
    if (*error) drop_watches();
    ReleaseSRWLockExclusive(&wst_watch_lock);
    return *error == 0;
}

uint64_t wst_watch_count(void) { return (uint64_t)InterlockedCompareExchange64(&wst_events, 0, 0); }

void wst_watch_stop(void) {
    AcquireSRWLockExclusive(&wst_watch_lock);
    drop_watches();
    ReleaseSRWLockExclusive(&wst_watch_lock);
}
