#ifndef CORETEMP_GPUMONITOR_H
#define CORETEMP_GPUMONITOR_H

#include "GpuBackend.h"
#include "GpuStats.h"
#include "Monitor.h"
#include "PdhQuery.h"
#include <memory>
#include <string>

namespace coretemp {

class GpuMonitor : public Monitor {
public:
    GpuMonitor();
    ~GpuMonitor() override;

    void init(const std::wstring& exeDir) override;

    void sample() override;

    void resetMinMax() override { g_.tempRange.reset(); }
    // Vereiste 39: 39. at least 4 useful const references for functions
    // De GUI leest de GPU-gegevens elke seconde; een const-referentie vermijdt dat de hele struct
    // telkens gekopieerd wordt.
    const GpuStats& stats() const { return g_; }

private:
    void initDxgi();

    void initCounters();

    void sampleCounters();

    GpuStats g_;
    std::unique_ptr<GpuBackend> backend_;   // NVML / ADL chosen at run time, nullptr when none works
    PdhQuery    query_;
    PDH_HCOUNTER engine_ = nullptr, memory_ = nullptr;
    bool engineOk_ = false, memoryOk_ = false;
};

}  // namespace coretemp

#endif  // CORETEMP_GPUMONITOR_H
