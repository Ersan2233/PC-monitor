#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// NvmlBackend.h - NVIDIA GPU sensors through NVML.

#include "core/Platform.h"
#include "core/Win32Handles.h"
#include "core/StringUtils.h"
#include "hardware/gpu/GpuStats.h"

namespace ct {

/* ======================================================================
 *  NVIDIA: NVML (nvml.dll ships with the NVIDIA driver)
 * ====================================================================== */
// Vereiste 58: useful (non trivial) usage of an external library (not Qt)
// NVML and AMD ADL are vendor APIs used for live GPU temperature, power, fan and VRAM queries.
// The monitor resolves the vendor functions dynamically and selects the backend matching the DXGI adapter.
class NvmlBackend {
public:
    NvmlBackend() = default;
    NvmlBackend(const NvmlBackend&) = delete;
    NvmlBackend& operator=(const NvmlBackend&) = delete;
    ~NvmlBackend() { shutdown(); }

    bool active() const { return device_ != nullptr; }

    bool init(GpuStats& g)
    {
        if (g.vendorId != 0x10DE) return false;
        for (const wchar_t* p : { L"nvml.dll",
                                  L"C:\\Windows\\System32\\nvml.dll",
                                  L"C:\\Program Files\\NVIDIA Corporation\\NVSMI\\nvml.dll",
                                  L"C:\\Program Files (x86)\\NVIDIA Corporation\\NVSMI\\nvml.dll" })
            if (lib_.load(p)) break;
        if (!lib_) return false;

        auto fnInit   = lib_.proc<FnVoid>("nvmlInit_v2");
        fnShutdown_   = lib_.proc<FnVoid>("nvmlShutdown");
        auto fnCount  = lib_.proc<FnCount>("nvmlDeviceGetCount_v2");
        auto fnHandle = lib_.proc<FnHandle>("nvmlDeviceGetHandleByIndex_v2");
        auto fnName   = lib_.proc<FnName>("nvmlDeviceGetName");
        auto fnDriver = lib_.proc<FnDriver>("nvmlSystemGetDriverVersion");
        temp_       = lib_.proc<FnUint>("nvmlDeviceGetTemperature");
        tempV_      = lib_.proc<FnTempV>("nvmlDeviceGetTemperatureV");
        clock_      = lib_.proc<FnUint>("nvmlDeviceGetClockInfo");
        threshold_  = lib_.proc<FnUint>("nvmlDeviceGetTemperatureThreshold");
        power_      = lib_.proc<FnU>("nvmlDeviceGetPowerUsage");
        fan_        = lib_.proc<FnU>("nvmlDeviceGetFanSpeed");
        util_       = lib_.proc<FnUtil>("nvmlDeviceGetUtilizationRates");
        mem_        = lib_.proc<FnMem>("nvmlDeviceGetMemoryInfo");
        pcieGen_    = lib_.proc<FnU>("nvmlDeviceGetCurrPcieLinkGeneration");
        pcieWidth_  = lib_.proc<FnU>("nvmlDeviceGetCurrPcieLinkWidth");
        pcieTput_   = lib_.proc<FnUint>("nvmlDeviceGetPcieThroughput");
        powerLimit_ = lib_.proc<FnU>("nvmlDeviceGetPowerManagementLimit");

        if (!fnInit || !fnHandle || (!tempV_ && !temp_)) { lib_.reset(); return false; }
        if (fnInit() != 0) { lib_.reset(); return false; }
        initialized_ = true;

        /* several NVIDIA cards: pick the one that matches the DXGI adapter name */
        unsigned count = 0;
        if (fnCount && fnName && fnCount(&count) == 0 && count > 1) {
            for (unsigned i = 0; i < count && !device_; ++i) {
                void* h = nullptr;
                char nm[96] = {};
                if (fnHandle(i, &h) == 0 && h && fnName(h, nm, sizeof nm) == 0) {
                    std::wstring w = str::widen(nm);
                    if (str::containsNoCase(g.name, w) || str::containsNoCase(w, g.name)) device_ = h;
                }
            }
        }
        if (!device_ && (fnHandle(0, &device_) != 0 || !device_)) { shutdown(); return false; }

        char buf[96] = {};
        if (fnName && fnName(device_, buf, sizeof buf) == 0) g.name = str::widen(buf);
        if (fnDriver && fnDriver(buf, sizeof buf) == 0) g.driver = str::widen(buf);
        g.tlimit = 0;   // only shown when the driver reports one
        unsigned thr = 0;
        if (threshold_ && threshold_(device_, 1, &thr) == 0 && thr > 0) g.tlimit = static_cast<int>(thr);
        return true;
    }

    void sample(GpuStats& g)
    {
        if (!device_) return;
        g.clearReadings();
        unsigned v = 0;

        if (tempV_) {
            TempV1 t{};
            t.version = kTempV1Version;
            t.sensorType = 0;   // NVML_TEMPERATURE_GPU
            if (tempV_(device_, &t) == 0 && t.temperature > 0 && t.temperature < 150) {
                g.temp = t.temperature;
                g.tempOk = true;
            }
        }
        /* older drivers only expose the legacy symbol */
        if (!g.tempOk && temp_ && temp_(device_, 0, &v) == 0 && v > 0 && v < 150) {
            g.temp = v;
            g.tempOk = true;
        }
        g.trackTemperature();

        if (clock_ && clock_(device_, 0, &v) == 0) { g.coreOk = true; g.coreMhz = v; }
        if (clock_ && clock_(device_, 2, &v) == 0) { g.memOk = true;  g.memMhz = v; }
        if (power_ && power_(device_, &v) == 0)    { g.powerOk = true; g.power = v / 1000.0; }
        if (fan_ && fan_(device_, &v) == 0)        { g.fanOk = true;  g.fan = v; }

        Util u{};
        if (util_ && util_(device_, &u) == 0) {
            g.loadOk = true; g.load = u.gpu;
            g.memLoadOk = true; g.memLoad = u.memory;
        }
        Mem m{};
        if (mem_ && mem_(device_, &m) == 0) {
            g.usedOk = true;
            g.vramUsed = m.used;
            g.vramFree = m.free;
            if (m.total) g.vram = m.total;
        }
        if (powerLimit_ && powerLimit_(device_, &v) == 0) { g.powerLimitOk = true; g.powerLimit = v / 1000.0; }

        unsigned gen = 0, width = 0;
        if (pcieGen_ && pcieWidth_ && pcieGen_(device_, &gen) == 0 && pcieWidth_(device_, &width) == 0) {
            g.pcieGen = gen; g.pcieWidth = width; g.pcieOk = true;
        }
        if (pcieTput_) {
            unsigned tx = 0, rx = 0;
            bool txOk = pcieTput_(device_, 0, &tx) == 0;
            bool rxOk = pcieTput_(device_, 1, &rx) == 0;
            g.pcieRateOk = txOk || rxOk;
            if (g.pcieRateOk) { g.pcieTx = tx; g.pcieRx = rx; }
        }
    }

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

    void shutdown()
    {
        if (initialized_ && fnShutdown_) fnShutdown_();
        initialized_ = false;
        device_ = nullptr;
        lib_.reset();
    }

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

}  // namespace ct
