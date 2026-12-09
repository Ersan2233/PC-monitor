#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// AdlBackend.h - AMD GPU sensors through ADL.

#include "core/Platform.h"
#include "core/StringUtils.h"
#include "core/Win32Handles.h"
#include "hardware/gpu/GpuStats.h"

namespace ct {

/* ======================================================================
 *  AMD: ADL (atiadlxx.dll ships with the AMD driver)
 *  Best effort: uses the Overdrive5 calls, which older Radeon cards support.
 *  On cards where these calls are not supported the temperature stays "N/A".
 * ====================================================================== */
class AdlBackend {
public:
    AdlBackend() = default;
    AdlBackend(const AdlBackend&) = delete;
    AdlBackend& operator=(const AdlBackend&) = delete;
    ~AdlBackend() { shutdown(); }

    bool active() const { return adapter_ >= 0; }

    bool init(const GpuStats& g)
    {
        if (g.vendorId != 0x1002) return false;
        if (!lib_.load(L"atiadlxx.dll") && !lib_.load(L"atiadlxy.dll")) return false;

        auto create   = lib_.proc<CreateFn>("ADL_Main_Control_Create");
        destroy_      = lib_.proc<DestroyFn>("ADL_Main_Control_Destroy");
        auto count    = lib_.proc<CountFn>("ADL_Adapter_NumberOfAdapters_Get");
        auto infoGet  = lib_.proc<InfoFn>("ADL_Adapter_AdapterInfo_Get");
        temperature_  = lib_.proc<TempFn>("ADL_Overdrive5_Temperature_Get");
        activity_     = lib_.proc<ActivityFn>("ADL_Overdrive5_CurrentActivity_Get");
        fan_          = lib_.proc<FanFn>("ADL_Overdrive5_FanSpeed_Get");
        if (!create || !destroy_ || !count || !infoGet || (!temperature_ && !activity_)) { lib_.reset(); return false; }
        if (create(&AdlBackend::allocate, 1) != 0) { lib_.reset(); return false; }
        created_ = true;

        int n = 0;
        if (count(&n) != 0 || n <= 0) { shutdown(); return false; }
        std::vector<AdapterInfo> infos(static_cast<size_t>(n));
        if (infoGet(infos.data(), n * static_cast<int>(sizeof(AdapterInfo))) != 0) { shutdown(); return false; }

        int best = -1;
        for (const auto& a : infos) {
            if (a.vendorId != 0x1002 || !a.present) continue;
            if (best < 0) best = a.index;
            if (str::containsNoCase(g.name, str::widen(a.name))) { best = a.index; break; }
        }
        if (best < 0) { shutdown(); return false; }
        adapter_ = best;

        /* only keep the backend when the card answers at least one query */
        Temperature t{ static_cast<int>(sizeof(Temperature)), 0 };
        Activity a{}; a.size = static_cast<int>(sizeof(Activity));
        bool works = (temperature_ && temperature_(adapter_, 0, &t) == 0) ||
                     (activity_ && activity_(adapter_, &a) == 0);
        if (!works) { shutdown(); return false; }
        return true;
    }

    void sample(GpuStats& g)
    {
        if (adapter_ < 0) return;
        g.clearReadings();

        Temperature t{ static_cast<int>(sizeof(Temperature)), 0 };
        if (temperature_ && temperature_(adapter_, 0, &t) == 0 && t.milliDegrees > 0) {
            g.temp = t.milliDegrees / 1000.0;
            if (g.temp > 0 && g.temp < 150) g.tempOk = true;
        }
        g.trackTemperature();

        Activity a{}; a.size = static_cast<int>(sizeof(Activity));
        if (activity_ && activity_(adapter_, &a) == 0) {
            if (a.engineClock > 0) { g.coreOk = true; g.coreMhz = a.engineClock / 100.0; }   // 10 kHz units
            if (a.memoryClock > 0) { g.memOk = true;  g.memMhz = a.memoryClock / 100.0; }
            if (a.activityPercent >= 0 && a.activityPercent <= 100) { g.loadOk = true; g.load = a.activityPercent; }
            if (a.currentBusLanes > 0) { g.pcieOk = true; g.pcieWidth = static_cast<UINT>(a.currentBusLanes); g.pcieGen = 0; }
        }
        FanSpeed f{ static_cast<int>(sizeof(FanSpeed)), 1 /* percent */, 0, 0 };
        if (fan_ && fan_(adapter_, 0, &f) == 0 && f.speed >= 0 && f.speed <= 100) { g.fanOk = true; g.fan = f.speed; }
    }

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

    void shutdown()
    {
        if (created_ && destroy_) destroy_();
        created_ = false;
        adapter_ = -1;
        lib_.reset();
    }

    Library lib_;
    bool    created_ = false;
    int     adapter_ = -1;
    DestroyFn destroy_ = nullptr;
    TempFn temperature_ = nullptr;
    ActivityFn activity_ = nullptr;
    FanFn fan_ = nullptr;
};

}  // namespace ct
