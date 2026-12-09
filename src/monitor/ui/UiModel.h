#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// UiModel.h - UI model: one Field = one owner-drawn text cell, plus the per-page field groups.

#include "core/Platform.h"
#include "core/Constants.h"
#include "core/StringUtils.h"

namespace ct {

/* ======================================================================
 *  UI model: one Field = one owner-drawn text cell
 * ====================================================================== */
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
    std::array<Field, MAX_MON> monName, monRes, monDepth, monInfo;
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
    std::array<Field, MAX_VOL> vol, volPc;
    std::array<Field, MAX_DRV> model, temp, wear;
    Field read, write, active, latency, iopsRead, iopsWrite;
    Field down, up, totalDown, totalUp;
    Field board, bios, os, uptime, power, battery;
};

struct CleanerUi { Field scanned, freed, status, userTemp, windowsTemp, prefetch, recycle, fileCount; };
struct OptimizerUi { Field ramStatus, dnsStatus, powerStatus, cpuLoad, ramLoad, diskLoad, netRate; };
struct ProcessUi {
    std::array<Field, PROC_ROWS> pid, name, memory, threads;
    std::array<DWORD, PROC_ROWS> pids{};
};

struct MonitorInfo {
    std::wstring name, resolution, depth, info;
};

/* deletes a GDI object (font, brush) automatically */
struct GdiDeleter {
    void operator()(void* o) const noexcept { if (o) DeleteObject(static_cast<HGDIOBJ>(o)); }
};
using UniqueGdi = std::unique_ptr<void, GdiDeleter>;

}  // namespace ct
