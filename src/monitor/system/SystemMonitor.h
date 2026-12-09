#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// SystemMonitor.h - System monitor: RAM, commit, processes, disk, network, OS and power.

#include "core/Platform.h"
#include "core/PdhQuery.h"
#include "core/StringUtils.h"
#include "core/Win32Handles.h"

namespace ct {

/* ======================================================================
 *  System monitor: RAM, commit, processes, disk activity, network, OS, power
 * ====================================================================== */
struct SystemStats {
    double ramTotal = 0, ramAvail = 0, ramCache = 0;
    double commitUsed = 0, commitLimit = 0, pageTotal = 0, pageUsed = 0;
    DWORD  procs = 0, threads = 0, handles = 0;
    double diskActive = 0, diskRead = 0, diskWrite = 0, diskLatencyMs = 0, iopsRead = 0, iopsWrite = 0;
    double netDown = 0, netUp = 0, netTotalDown = 0, netTotalUp = 0;
    std::wstring os = L"--", computer = L"--", powerSource = L"--", battery = L"--";
};

class SystemMonitor {
public:
    void init()
    {
        readOs();
        if (!query_.open()) return;
        diskOk_ = query_.add(L"\\PhysicalDisk(_Total)\\% Disk Time", dTime_)
               && query_.add(L"\\PhysicalDisk(_Total)\\Disk Read Bytes/sec", dRead_)
               && query_.add(L"\\PhysicalDisk(_Total)\\Disk Write Bytes/sec", dWrite_);
        latOk_  = query_.add(L"\\PhysicalDisk(_Total)\\Avg. Disk sec/Transfer", dLat_);
        iopsOk_ = query_.add(L"\\PhysicalDisk(_Total)\\Disk Reads/sec", iopsR_)
               && query_.add(L"\\PhysicalDisk(_Total)\\Disk Writes/sec", iopsW_);
        netOk_  = query_.add(L"\\Network Interface(*)\\Bytes Received/sec", nRx_)
               && query_.add(L"\\Network Interface(*)\\Bytes Sent/sec", nTx_);
        query_.collect();
    }

    void sample(int refreshMs)
    {
        MEMORYSTATUSEX ms{};
        ms.dwLength = sizeof ms;
        if (GlobalMemoryStatusEx(&ms)) {
            s_.ramTotal = static_cast<double>(ms.ullTotalPhys);
            s_.ramAvail = static_cast<double>(ms.ullAvailPhys);
            s_.pageTotal = static_cast<double>(ms.ullTotalPageFile);
            double pageAvail = static_cast<double>(ms.ullAvailPageFile);
            s_.pageUsed = s_.pageTotal > pageAvail ? s_.pageTotal - pageAvail : 0.0;
        }
        PERFORMANCE_INFORMATION pi{};
        pi.cb = sizeof pi;
        if (GetPerformanceInfo(&pi, sizeof pi)) {
            double ps = static_cast<double>(pi.PageSize);
            s_.ramCache    = static_cast<double>(pi.SystemCache) * ps;
            s_.commitUsed  = static_cast<double>(pi.CommitTotal) * ps;
            s_.commitLimit = static_cast<double>(pi.CommitLimit) * ps;
            s_.procs = pi.ProcessCount; s_.threads = pi.ThreadCount; s_.handles = pi.HandleCount;
        }

        if (query_.collect()) {
            double v;
            if (diskOk_) {
                if (PdhQuery::value(dTime_, v))  s_.diskActive = std::min(v, 100.0);
                if (PdhQuery::value(dRead_, v))  s_.diskRead = v;
                if (PdhQuery::value(dWrite_, v)) s_.diskWrite = v;
            }
            if (latOk_ && PdhQuery::value(dLat_, v)) s_.diskLatencyMs = v * 1000.0;
            if (iopsOk_) {
                if (PdhQuery::value(iopsR_, v)) s_.iopsRead = v;
                if (PdhQuery::value(iopsW_, v)) s_.iopsWrite = v;
            }
            if (netOk_) {
                s_.netDown = maxOf(PdhQuery::items(nRx_));
                s_.netUp   = maxOf(PdhQuery::items(nTx_));
                s_.netTotalDown += s_.netDown * (refreshMs / 1000.0);
                s_.netTotalUp   += s_.netUp * (refreshMs / 1000.0);
            }
        }
        samplePowerStatus();
    }

    void resetNetworkTotals() { s_.netTotalDown = s_.netTotalUp = 0.0; }
    const SystemStats& stats() const { return s_; }

private:
    static double maxOf(const std::vector<PdhItem>& items)
    {
        double best = 0;
        for (const auto& i : items) best = std::max(best, i.value);
        return best;
    }

    void readOs()
    {
        using RtlGetVersionFn = LONG (WINAPI*)(OSVERSIONINFOW*);
        auto rgv = getProc<RtlGetVersionFn>(GetModuleHandleA("ntdll.dll"), "RtlGetVersion");
        OSVERSIONINFOW vi{};
        vi.dwOSVersionInfoSize = sizeof vi;
        if (rgv && rgv(&vi) == 0)
            s_.os = str::format(L"Windows %ls (build %lu)", vi.dwBuildNumber >= 22000 ? L"11" : L"10", vi.dwBuildNumber);
        wchar_t name[64];
        DWORD n = 63;
        if (GetComputerNameW(name, &n)) s_.computer = name;
    }

    void samplePowerStatus()
    {
        SYSTEM_POWER_STATUS sps;
        if (!GetSystemPowerStatus(&sps)) { s_.powerSource = L"--"; s_.battery = L"--"; return; }

        s_.powerSource = sps.ACLineStatus == 1 ? L"AC Power" : (sps.ACLineStatus == 0 ? L"Battery" : L"Unknown");
        if (sps.BatteryFlag & 128) {
            s_.battery = L"N/A (Desktop)";
        } else if (sps.BatteryLifePercent != 255) {
            if (sps.BatteryFlag & 8)
                s_.battery = str::format(L"%u%% (Charging)", static_cast<unsigned>(sps.BatteryLifePercent));
            else if (sps.BatteryLifeTime != static_cast<DWORD>(-1) && sps.BatteryLifeTime > 0)
                s_.battery = str::format(L"%u%% (%uM rem)", static_cast<unsigned>(sps.BatteryLifePercent),
                                         static_cast<unsigned>(sps.BatteryLifeTime / 60));
            else
                s_.battery = str::format(L"%u%%", static_cast<unsigned>(sps.BatteryLifePercent));
        } else {
            s_.battery = L"--";
        }
    }

    SystemStats s_;
    PdhQuery query_;
    PDH_HCOUNTER dTime_ = nullptr, dRead_ = nullptr, dWrite_ = nullptr, dLat_ = nullptr;
    PDH_HCOUNTER iopsR_ = nullptr, iopsW_ = nullptr, nRx_ = nullptr, nTx_ = nullptr;
    bool diskOk_ = false, latOk_ = false, iopsOk_ = false, netOk_ = false;
};

}  // namespace ct
