// GpuStats.h - everything we know about the graphics card (plain data + small helpers)
#ifndef CORETEMP_GPUSTATS_H
#define CORETEMP_GPUSTATS_H

#include "MinMaxTracker.h"
#include "Platform.h"

#include <cstdint>
#include <string>

namespace coretemp {

struct GpuStats {
    bool found = false;
    std::wstring name, vendor, driver, luidStr, note;
    UINT   vendorId = 0;
    UINT64 vram = 0;
    LUID   luid{};

    double temp = 0, load = 0, coreMhz = 0, memMhz = 0;
    double power = 0, fan = 0, memLoad = 0, powerLimit = 0, pcieRx = 0, pcieTx = 0;
    MinMaxTracker<double> tempRange;          // min / max temperature since the last reset
    UINT64 vramUsed = 0, vramFree = 0;
    int    tlimit = 0;

    // Vereiste 37: 37. 2 useful unsigned chars or other better usage of memory efficient type
    // PCIe-generatie (1..6) en linkbreedte (1..16) passen in één byte: uint8_t in plaats van een
    // int van 4 bytes.
    std::uint8_t pcieGen = 0, pcieWidth = 0;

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
        if (tempOk) tempRange.add(temp);
    }
};

}  // namespace coretemp

#endif  // CORETEMP_GPUSTATS_H
