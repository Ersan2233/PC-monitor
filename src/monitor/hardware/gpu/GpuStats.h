#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// GpuStats.h - Plain data describing one GPU and its live sensor readings.

#include "core/Platform.h"

namespace ct {

/* ======================================================================
 *  GPU data
 * ====================================================================== */
struct GpuStats {
    bool found = false;
    std::wstring name, vendor, driver, luidStr, note;
    UINT   vendorId = 0;
    UINT64 vram = 0;
    LUID   luid{};

    double temp = 0, tmin = 1e9, tmax = -1e9, load = 0, coreMhz = 0, memMhz = 0;
    double power = 0, fan = 0, memLoad = 0, powerLimit = 0, pcieRx = 0, pcieTx = 0;
    UINT64 vramUsed = 0, vramFree = 0;
    int    tlimit = 0;
    UINT   pcieGen = 0, pcieWidth = 0;

    bool tempOk = false, coreOk = false, memOk = false, powerOk = false, fanOk = false;
    bool usedOk = false, loadOk = false, memLoadOk = false, powerLimitOk = false;
    bool pcieOk = false, pcieRateOk = false;

    void clearReadings()
    {
        tempOk = coreOk = memOk = powerOk = fanOk = usedOk = loadOk = false;
        memLoadOk = powerLimitOk = pcieOk = pcieRateOk = false;
    }
    void trackTemperature()
    {
        if (!tempOk) return;
        tmin = std::min(tmin, temp);
        tmax = std::max(tmax, temp);
    }
};

}  // namespace ct
