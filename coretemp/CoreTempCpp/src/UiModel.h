// UiModel.h - the text cells of the window: one Field = one owner-drawn cell
#ifndef CORETEMP_UIMODEL_H
#define CORETEMP_UIMODEL_H

#include "Config.h"
#include "Platform.h"
#include "StringUtil.h"

#include <array>
#include <string>
#include <vector>

namespace coretemp {

class Field {
public:
    void attach(HWND h) { hwnd_ = h; last_.clear(); }
    HWND hwnd() const { return hwnd_; }

    /* only touches the window when the text really changed (avoids flicker) */
    void set(const std::wstring& text)
    {
        if (text == last_) return;
        last_ = text;
        SetWindowTextW(hwnd_, text.c_str());
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    template <typename... Args>
    void setf(const wchar_t* fmt, const Args&... args) { set(str::format(fmt, args...)); }

private:
    HWND hwnd_ = nullptr;
    std::wstring last_;
};

struct TempTable {
    Field tjMax;
    std::vector<Field> current, min, max, power;
};

struct CpuUi {
    Field model, platform, vid, cache, revision, lithography, cpuid, pkgPower;
    std::vector<Field> freq, load;                 // one per core
    TempTable temps;
    std::array<Field, Config::kMaxMonitors> monName, monRes, monDepth, monInfo;
    HWND status = nullptr;
};

struct GpuUi {
    Field name, driver, vendor, vram, core, coreLoad, mem, memLoad, vramUse, fan, power;
    Field vramFree, powerLimit, pcie, pcieRate;
    TempTable temps;
    HWND note = nullptr;
    /* system memory block (shares the middle column) */
    Field ramType, ramModules, ramTotal, ramUse, ramUsePc, ramAvail, ramAvailPc, ramCache, ramPage;
    Field ramCommit, ramCommitPc, procs, threads, handles;
};

struct StorageUi {
    Field computer;
    std::array<Field, Config::kMaxVolumes> vol, volPc;
    std::array<Field, Config::kMaxDrives> model, temp, wear;
    Field read, write, active, latency, iopsRead, iopsWrite;
    Field down, up, totalDown, totalUp;
    Field board, bios, os, uptime, power, battery;
};

struct CleanerUi { Field scanned, freed, status, userTemp, windowsTemp, prefetch, recycle, fileCount; };
struct OptimizerUi { Field ramStatus, dnsStatus, powerStatus, cpuLoad, ramLoad, diskLoad, netRate; };
struct ProcessUi {
    std::array<Field, Config::kProcessRows> pid, name, memory, threads;
    std::array<DWORD, Config::kProcessRows> pids{};
};

struct MonitorInfo {
    std::wstring name, resolution, depth, info;
};

}  // namespace coretemp

#endif  // CORETEMP_UIMODEL_H
