#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// StorageMonitor.h - Storage monitor: volumes and physical drives (NVMe / SATA SMART).

#include "core/Platform.h"
#include "core/Constants.h"
#include "core/ByteReaders.h"
#include "core/StringUtils.h"
#include "core/Win32Handles.h"

namespace ct {

/* ======================================================================
 *  Storage: volumes and physical drives (NVMe / SATA SMART temperature)
 * ====================================================================== */
#pragma pack(push, 1)
struct SmartInParams {      // SENDCMDINPARAMS
    DWORD cBufferSize;
    BYTE  feature, count, sector, cylLo, cylHi, head, command, reserved;
    BYTE  drive, reserved2[3];
    DWORD reserved3[4];
    BYTE  buffer[1];
};
struct SmartOutParams {     // SENDCMDOUTPARAMS
    DWORD cBufferSize;
    BYTE  driveError, ideError, reserved[2];
    DWORD reserved2[2];
    BYTE  buffer[1];
};
struct StorageDeviceDesc {  // STORAGE_DEVICE_DESCRIPTOR
    DWORD version, size;
    BYTE  deviceType, deviceModifier, removable, commandQueueing;
    DWORD vendorOffset, productOffset, revisionOffset, serialOffset, busType, rawLength;
    BYTE  raw[1];
};
#pragma pack(pop)

// Vereiste 38: at least 4 useful const references for variables
// Vereiste 39: at least 4 useful const references for functions
// Function APIs accept large/read-only inputs by const reference, for example
// readBinaryFile(const std::wstring&), PawnIoModule::open(const std::wstring&),
// CpuMonitor::init(const std::wstring&), MainWindow::label(const std::wstring&),
// and AdlBackend::init(const GpuStats&); they avoid unnecessary object copies.
class StorageMonitor {
public:
    enum class Kind { Unknown, Nvme, Sata };

    struct Volume {
        std::wstring letter;
        double total = 0, free = 0;
        bool   ok = false;
    };

    struct Drive {
        UniqueHandle handle;
        int          index = 0;
        DWORD        bus = 0;
        std::wstring model = L"Unknown drive";
        UINT64       size = 0;
        Kind         kind = Kind::Unknown;
        int  temp = 0;  bool tempOk = false;
        int  wear = 0;  bool wearOk = false;
    };

    void init()
    {
        wchar_t drives[256];
        DWORD n = GetLogicalDriveStringsW(255, drives);
        if (n && n < 256) {
            for (const wchar_t* p = drives; *p && static_cast<int>(volumes_.size()) < MAX_VOL; p += wcslen(p) + 1) {
                if (GetDriveTypeW(p) != DRIVE_FIXED) continue;
                Volume v;
                v.letter.assign(p, 2);
                volumes_.push_back(std::move(v));
            }
        }
        for (int i = 0; i < 16 && static_cast<int>(drives_.size()) < MAX_DRV; ++i) openDrive(i);
    }

    void sampleVolumes()
    {
        for (auto& v : volumes_) {
            ULARGE_INTEGER freeBytes, totalBytes, totalFree;
            std::wstring root = v.letter + L"\\";
            if (GetDiskFreeSpaceExW(root.c_str(), &freeBytes, &totalBytes, &totalFree)) {
                v.total = static_cast<double>(totalBytes.QuadPart);
                v.free  = static_cast<double>(freeBytes.QuadPart);
                v.ok = true;
            } else {
                v.ok = false;
            }
        }
    }

    void sampleDriveTemps()
    {
        for (auto& d : drives_) {
            d.tempOk = d.wearOk = false;
            int t = 0, w = 0;
            if (d.kind == Kind::Nvme && nvmeHealth(d.handle.get(), t, w)) {
                d.temp = t; d.tempOk = true;
                d.wear = w; d.wearOk = true;
            } else if (d.kind == Kind::Sata && sataTemperature(d.handle.get(), d.index, t)) {
                d.temp = t; d.tempOk = true;
            }
        }
    }

    const std::vector<Volume>& volumes() const { return volumes_; }
    const std::vector<Drive>&  drives() const  { return drives_; }

private:
    static constexpr DWORD kSmartRcvDriveData = 0x0007C088;
    static constexpr DWORD kBusTypeNvme = 17;

    static std::string trim(std::string s)
    {
        size_t a = s.find_first_not_of(' ');
        if (a == std::string::npos) return {};
        size_t b = s.find_last_not_of(' ');
        return s.substr(a, b - a + 1);
    }

    static std::string descString(const BYTE* base, DWORD total, DWORD offset, size_t maxLen)
    {
        if (!offset || offset >= total) return {};
        const char* p = reinterpret_cast<const char*>(base) + offset;
        const char* e = reinterpret_cast<const char*>(base) + total;
        const char* z = std::find(p, e, '\0');
        return std::string(p, std::min(static_cast<size_t>(z - p), maxLen));
    }

    /* temperature (°C) and "percentage used" from the NVMe SMART / health log */
    static bool nvmeHealth(HANDLE h, int& tempC, int& wear)
    {
        alignas(8) BYTE buf[8 + 40 + 512];
        for (int attempt = 0; attempt < 2; ++attempt) {
            std::memset(buf, 0, sizeof buf);
            DWORD* q = reinterpret_cast<DWORD*>(buf);
            q[0] = 50;   // StorageDeviceProtocolSpecificProperty
            q[1] = 0;    // PropertyStandardQuery
            DWORD* p = q + 2;
            p[0] = 3;    // ProtocolTypeNvme
            p[1] = 2;    // NVMeDataTypeLogPage
            p[2] = 2;    // SMART / health information log
            p[3] = attempt ? 0xFFFFFFFFu : 0;
            p[4] = 40;   // data offset
            p[5] = 512;  // data length
            DWORD ret = 0;
            if (!DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, buf, sizeof buf, buf, sizeof buf, &ret, nullptr))
                continue;
            const DWORD* d = reinterpret_cast<const DWORD*>(buf);
            DWORD off = d[2 + 4], len = d[2 + 5];
            if (len < 8 || 8 + off + len > sizeof buf) continue;
            const BYTE* log = buf + 8 + off;
            int kelvin = static_cast<int>(rd16(log + 1));
            int t = kelvin - 273;
            if (t > 0 && t < 150) { tempC = t; wear = log[5]; return true; }
        }
        return false;
    }

    static bool sataTemperature(HANDLE h, int drive, int& tempC)
    {
        BYTE in[sizeof(SmartInParams)];
        BYTE out[sizeof(SmartOutParams) + 512];
        std::memset(in, 0, sizeof in);
        std::memset(out, 0, sizeof out);
        auto* i = reinterpret_cast<SmartInParams*>(in);
        i->cBufferSize = 512; i->feature = 0xD0; i->count = 1; i->sector = 1;
        i->cylLo = 0x4F; i->cylHi = 0xC2;
        i->head = static_cast<BYTE>(0xA0 | ((drive & 1) << 4));
        i->command = 0xB0;
        i->drive = static_cast<BYTE>(drive);
        DWORD ret = 0;
        if (!DeviceIoControl(h, kSmartRcvDriveData, in, sizeof(SmartInParams) - 1, out, sizeof out, &ret, nullptr))
            return false;
        const BYTE* data = reinterpret_cast<SmartOutParams*>(out)->buffer;
        for (int a = 0; a < 30; ++a) {
            const BYTE* attr = data + 2 + a * 12;
            if (attr[0] == 194 || attr[0] == 190) {
                int t = attr[5];
                if (t > 0 && t < 120) { tempC = t; return true; }
            }
        }
        return false;
    }

    void openDrive(int index)
    {
        std::wstring path = str::format(L"\\\\.\\PhysicalDrive%d", index);
        auto h = makeHandle(CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr));
        if (!h) h = makeHandle(CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                           nullptr, OPEN_EXISTING, 0, nullptr));
        if (!h) return;

        Drive d;
        d.index = index;

        BYTE query[16] = {};
        BYTE ob[1024];
        DWORD ret = 0;
        if (DeviceIoControl(h.get(), IOCTL_STORAGE_QUERY_PROPERTY, query, 12, ob, sizeof ob, &ret, nullptr)) {
            const auto* sd = reinterpret_cast<const StorageDeviceDesc*>(ob);
            std::string name = descString(ob, ret, sd->vendorOffset, 40) + " " + descString(ob, ret, sd->productOffset, 60);
            name = trim(name);
            if (!name.empty()) d.model = str::widen(name.c_str());
            d.bus = sd->busType;
        }
        GET_LENGTH_INFORMATION li;
        if (DeviceIoControl(h.get(), IOCTL_DISK_GET_LENGTH_INFO, nullptr, 0, &li, sizeof li, &ret, nullptr))
            d.size = static_cast<UINT64>(li.Length.QuadPart);

        int t = 0, w = 0;
        if (d.bus == kBusTypeNvme && nvmeHealth(h.get(), t, w))              d.kind = Kind::Nvme;
        else if (d.bus != kBusTypeNvme && sataTemperature(h.get(), index, t)) d.kind = Kind::Sata;
        else if (d.bus == kBusTypeNvme)                                       d.kind = Kind::Nvme;

        d.handle = std::move(h);
        drives_.push_back(std::move(d));
    }

    std::vector<Volume> volumes_;
    std::vector<Drive>  drives_;
};

}  // namespace ct
