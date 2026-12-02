#ifndef CORETEMP_STORAGEMONITOR_H
#define CORETEMP_STORAGEMONITOR_H

#include "Config.h"
#include "Monitor.h"
#include "Platform.h"
#include "WinUtil.h"
#include <string>
#include <vector>

namespace coretemp {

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

class StorageMonitor : public Monitor {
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

    StorageMonitor();
    ~StorageMonitor() override;

    void init(const std::wstring& exeDir) override;

    /* volumes every tick, drive temperatures (slow IOCTLs) only every 3rd tick */
    void sample() override;

    void sampleVolumes();

    void sampleDriveTemps();

    const std::vector<Volume>& volumes() const { return volumes_; }
    const std::vector<Drive>&  drives() const  { return drives_; }

private:
    static constexpr DWORD kSmartRcvDriveData = 0x0007C088;
    static constexpr DWORD kBusTypeNvme = 17;

    static std::string trim(std::string s);

    static std::string descString(const BYTE* base, DWORD total, DWORD offset, size_t maxLen);

    /* temperature (°C) and "percentage used" from the NVMe SMART / health log */
    static bool nvmeHealth(HANDLE h, int& tempC, int& wear);

    static bool sataTemperature(HANDLE h, int drive, int& tempC);

    void openDrive(int index);

    int tick_ = 0;
    std::vector<Volume> volumes_;
    std::vector<Drive>  drives_;
};

}  // namespace coretemp

#endif  // CORETEMP_STORAGEMONITOR_H
