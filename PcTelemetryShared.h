#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once prevents this shared-memory contract from being defined twice.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <cwchar>

namespace ct::telemetry {

// Fixed-size POD layout: both processes map exactly the same Windows structure.
// uint8_t flags keep availability metadata compact and avoid fake sensor values.
// Vereiste 37: 2 useful unsigned chars or other better usage of memory efficient type
// Availability flags (for example cpuTempAvailable and gpuTempAvailable) use uint8_t
// rather than a full int because each flag only needs to store 0 or 1.
struct SharedSnapshot {
    std::uint32_t magic = 0;
    std::uint32_t version = 1;
    std::uint64_t updatedAtMs = 0;

    double cpuTemp = 0.0;
    double cpuLoad = 0.0;
    double cpuPower = 0.0;
    double gpuTemp = 0.0;
    double gpuLoad = 0.0;
    double gpuPower = 0.0;
    double gpuFanPercent = 0.0;
    double ramUsage = 0.0;
    std::uint64_t ramUsedBytes = 0;
    std::uint64_t ramTotalBytes = 0;
    std::uint64_t gpuVramUsedBytes = 0;
    std::uint64_t gpuVramTotalBytes = 0;

    std::uint8_t cpuTempAvailable = 0;
    std::uint8_t cpuLoadAvailable = 0;
    std::uint8_t cpuPowerAvailable = 0;
    std::uint8_t gpuAvailable = 0;
    std::uint8_t gpuTempAvailable = 0;
    std::uint8_t gpuLoadAvailable = 0;
    std::uint8_t gpuPowerAvailable = 0;
    std::uint8_t gpuFanAvailable = 0;
    std::uint8_t ramAvailable = 0;
    std::uint8_t gpuVramAvailable = 0;
    std::uint8_t storageTempAvailable = 0;
    std::uint8_t reserved[5]{};

    wchar_t cpuModel[128]{};
    wchar_t gpuModel[128]{};
    wchar_t motherboardModel[128]{};
    wchar_t storageModel[128]{};
    int storageTempC = 0;
};

inline constexpr std::uint32_t kSharedMagic = 0x43545043; // "CTPC"
inline constexpr std::uint32_t kSharedVersion = 1;
inline constexpr wchar_t kMappingName[] = L"Local\\CoreTempCpp.Telemetry.V1";
inline constexpr wchar_t kMutexName[] = L"Local\\CoreTempCpp.TelemetryMutex.V1";

// Shared-memory IPC transports measured hardware telemetry from the monitor
// process to the separate Qt Quick 3D viewer; it is not itself hardware access.
class Publisher {
public:
    Publisher() = default;
    Publisher(const Publisher&) = delete;
    Publisher& operator=(const Publisher&) = delete;

    ~Publisher() { close(); }

    bool open() {
        close();
        mutex_ = CreateMutexW(nullptr, FALSE, kMutexName);
        if (!mutex_) return false;

        mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                      0, static_cast<DWORD>(sizeof(SharedSnapshot)), kMappingName);
        if (!mapping_) {
            close();
            return false;
        }
        const bool mappingAlreadyExists = (GetLastError() == ERROR_ALREADY_EXISTS);

        view_ = static_cast<SharedSnapshot*>(MapViewOfFile(mapping_, FILE_MAP_ALL_ACCESS,
                                                            0, 0, sizeof(SharedSnapshot)));
        if (!view_) {
            close();
            return false;
        }

        const DWORD wait = WaitForSingleObject(mutex_, 1000);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) {
            close();
            return false;
        }
        if (!mappingAlreadyExists) {
            *view_ = SharedSnapshot{};
            view_->magic = kSharedMagic;
            view_->version = kSharedVersion;
        }
        ReleaseMutex(mutex_);
        return true;
    }

    bool publish(const SharedSnapshot& snapshot) {
        if (!view_ || !mutex_) return false;
        const DWORD wait = WaitForSingleObject(mutex_, 1000);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) return false;
        *view_ = snapshot;
        view_->magic = kSharedMagic;
        view_->version = kSharedVersion;
        MemoryBarrier();
        ReleaseMutex(mutex_);
        return true;
    }

    void close() noexcept {
        if (view_) { UnmapViewOfFile(view_); view_ = nullptr; }
        if (mapping_) { CloseHandle(mapping_); mapping_ = nullptr; }
        if (mutex_) { CloseHandle(mutex_); mutex_ = nullptr; }
    }

private:
    HANDLE mapping_ = nullptr;
    HANDLE mutex_ = nullptr;
    SharedSnapshot* view_ = nullptr;
};

// Read side used by the Qt viewer. A mutex protects the structure while it is
// copied so the UI never displays a partially updated sensor snapshot.
class Reader {
public:
    Reader() = default;
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;
    ~Reader() { close(); }

    bool read(SharedSnapshot& destination) {
        if (!view_ && !open()) return false;
        const DWORD wait = WaitForSingleObject(mutex_, 100);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) return false;
        destination = *view_;
        MemoryBarrier();
        ReleaseMutex(mutex_);

        if (destination.magic != kSharedMagic || destination.version != kSharedVersion ||
            destination.updatedAtMs == 0) return false;
        const ULONGLONG now = GetTickCount64();
        return now >= destination.updatedAtMs && now - destination.updatedAtMs <= 4000;
    }

    void close() noexcept {
        if (view_) { UnmapViewOfFile(view_); view_ = nullptr; }
        if (mapping_) { CloseHandle(mapping_); mapping_ = nullptr; }
        if (mutex_) { CloseHandle(mutex_); mutex_ = nullptr; }
    }

private:
    bool open() {
        close();
        mapping_ = OpenFileMappingW(FILE_MAP_READ, FALSE, kMappingName);
        if (!mapping_) return false;
        mutex_ = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, kMutexName);
        if (!mutex_) { close(); return false; }
        view_ = static_cast<const SharedSnapshot*>(MapViewOfFile(mapping_, FILE_MAP_READ,
                                                                 0, 0, sizeof(SharedSnapshot)));
        if (!view_) { close(); return false; }
        return true;
    }

    HANDLE mapping_ = nullptr;
    HANDLE mutex_ = nullptr;
    const SharedSnapshot* view_ = nullptr;
};

} // namespace ct::telemetry
