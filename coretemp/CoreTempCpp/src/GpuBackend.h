#ifndef CORETEMP_GPUBACKEND_H
#define CORETEMP_GPUBACKEND_H

#include "GpuStats.h"
#include "StringUtil.h"
#include "WinUtil.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace coretemp {

class GpuBackend {
public:
    virtual ~GpuBackend();

    /* returns false when this vendor library cannot be used on this PC */
    virtual bool init(GpuStats& g) = 0;
    /* fills the sensor fields of g (temperature, clocks, fan, ...) */
    virtual void sample(GpuStats& g) = 0;
    /* true when the backend measures load AND VRAM itself (NVML); false = Windows counters fill those in */
    virtual bool isAuthoritative() const = 0;
    virtual std::wstring sensorNote() const = 0;

    /* factory: tries the vendor libraries; returns nullptr when none works */
    static std::unique_ptr<GpuBackend> create(GpuStats& g);
};

// Vereiste 58: 58. useful (non trivial) usage of an external library (not Qt)
// NVML (nvml.dll uit de NVIDIA-driver) wordt tijdens het uitvoeren geladen en bevraagd naar
// temperatuur, kloksnelheden, ventilator, vermogen, belasting, VRAM en PCIe-verbinding van de
// videokaart.
class NvmlBackend final : public GpuBackend {
public:
    NvmlBackend() = default;
    NvmlBackend(const NvmlBackend&) = delete;
    NvmlBackend& operator=(const NvmlBackend&) = delete;
    ~NvmlBackend() { shutdown(); }

    bool init(GpuStats& g) override;

    bool isAuthoritative() const override { return true; }
    std::wstring sensorNote() const override { return L"GPU sensors: NVIDIA NVML"; }

    void sample(GpuStats& g) override;

private:
    struct Util { unsigned gpu, memory; };
    struct Mem  { unsigned long long total, free, used; };
    struct TempV1 { unsigned version, sensorType; int temperature; };
    static constexpr unsigned kTempV1Version = static_cast<unsigned>(sizeof(TempV1) | (1u << 24));

    using FnVoid   = int (*)(void);
    using FnCount  = int (*)(unsigned*);
    using FnHandle = int (*)(unsigned, void**);
    using FnName   = int (*)(void*, char*, unsigned);
    using FnDriver = int (*)(char*, unsigned);
    using FnUint   = int (*)(void*, int, unsigned*);
    using FnU      = int (*)(void*, unsigned*);
    using FnUtil   = int (*)(void*, Util*);
    using FnMem    = int (*)(void*, Mem*);
    using FnTempV  = int (*)(void*, TempV1*);

    void shutdown();

    Library lib_;
    void*   device_ = nullptr;
    bool    initialized_ = false;
    FnVoid  fnShutdown_ = nullptr;
    FnUint  temp_ = nullptr, clock_ = nullptr, threshold_ = nullptr, pcieTput_ = nullptr;
    FnU     power_ = nullptr, fan_ = nullptr, pcieGen_ = nullptr, pcieWidth_ = nullptr, powerLimit_ = nullptr;
    FnUtil  util_ = nullptr;
    FnMem   mem_ = nullptr;
    FnTempV tempV_ = nullptr;
};

class AdlBackend final : public GpuBackend {
public:
    AdlBackend() = default;
    AdlBackend(const AdlBackend&) = delete;
    AdlBackend& operator=(const AdlBackend&) = delete;
    ~AdlBackend() { shutdown(); }

    bool init(GpuStats& g) override;

    bool isAuthoritative() const override { return false; }
    std::wstring sensorNote() const override { return L"GPU sensors: AMD ADL"; }

    void sample(GpuStats& g) override;

private:
    struct Temperature { int size; int milliDegrees; };
    struct Activity {
        int size, engineClock, memoryClock, vddc, activityPercent;
        int performanceLevel, currentBusSpeed, currentBusLanes, maximumBusLanes, reserved;
    };
    struct FanSpeed { int size, speedType, speed, flags; };
    struct AdapterInfo {
        int  size, index;
        char udid[256];
        int  bus, device, function, vendorId;
        char name[256], display[256];
        int  present, exist;
        char driverPath[256], driverPathExt[256], pnp[256];
        int  osDisplayIndex;
    };

    using AllocFn    = void* (WINAPI*)(int);
    using CreateFn   = int (*)(AllocFn, int);
    using DestroyFn  = int (*)(void);
    using CountFn    = int (*)(int*);
    using InfoFn     = int (*)(AdapterInfo*, int);
    using TempFn     = int (*)(int, int, Temperature*);
    using ActivityFn = int (*)(int, Activity*);
    using FanFn      = int (*)(int, int, FanSpeed*);

    static void* WINAPI allocate(int size) { return std::malloc(static_cast<size_t>(size)); }

    void shutdown();

    Library lib_;
    bool    created_ = false;
    int     adapter_ = -1;
    DestroyFn destroy_ = nullptr;
    TempFn temperature_ = nullptr;
    ActivityFn activity_ = nullptr;
    FanFn fan_ = nullptr;
};

}  // namespace coretemp

#endif  // CORETEMP_GPUBACKEND_H
