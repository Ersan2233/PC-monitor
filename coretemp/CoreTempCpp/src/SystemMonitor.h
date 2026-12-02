#ifndef CORETEMP_SYSTEMMONITOR_H
#define CORETEMP_SYSTEMMONITOR_H

#include "Monitor.h"
#include "PdhQuery.h"
#include "Platform.h"
#include <string>
#include <vector>

namespace coretemp {

struct SystemStats {
    double ramTotal = 0, ramAvail = 0, ramCache = 0;
    double commitUsed = 0, commitLimit = 0, pageTotal = 0, pageUsed = 0;
    DWORD  procs = 0, threads = 0, handles = 0;
    double diskActive = 0, diskRead = 0, diskWrite = 0, diskLatencyMs = 0, iopsRead = 0, iopsWrite = 0;
    double netDown = 0, netUp = 0, netTotalDown = 0, netTotalUp = 0;
    std::wstring os = L"--", computer = L"--", powerSource = L"--", battery = L"--";
};

class SystemMonitor : public Monitor {
public:
    SystemMonitor();
    ~SystemMonitor() override;

    void init(const std::wstring& exeDir) override;

    void sample() override;

    void resetMinMax() override { resetNetworkTotals(); }   // "Reset Min/Max" also zeroes the traffic totals
    void setIntervalMs(int ms) override { intervalMs_ = ms; }
    void resetNetworkTotals() { s_.netTotalDown = s_.netTotalUp = 0.0; }
    const SystemStats& stats() const { return s_; }

private:
    static double maxOf(const std::vector<PdhItem>& items);

    void readOs();

    void samplePowerStatus();

    SystemStats s_;
    int intervalMs_ = 1000;
    PdhQuery query_;
    PDH_HCOUNTER dTime_ = nullptr, dRead_ = nullptr, dWrite_ = nullptr, dLat_ = nullptr;
    PDH_HCOUNTER iopsR_ = nullptr, iopsW_ = nullptr, nRx_ = nullptr, nTx_ = nullptr;
    bool diskOk_ = false, latOk_ = false, iopsOk_ = false, netOk_ = false;
};

}  // namespace coretemp

#endif  // CORETEMP_SYSTEMMONITOR_H
