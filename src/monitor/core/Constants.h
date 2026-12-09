#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// Constants.h - Application-wide constants and Win32 command ids.

#include "core/Platform.h"

namespace ct {

/* ======================================================================
 *  Constants & command ids
 * ====================================================================== */
constexpr int MAX_CPUS  = 64;
constexpr int MAX_VOL   = 8;
constexpr int MAX_DRV   = 8;
constexpr int MAX_MON   = 4;
constexpr int TIMER_ID  = 1;
constexpr UINT WM_APP_SAMPLES_READY = WM_APP + 0x31;
constexpr int COL_W     = 340;
constexpr int NTHEMES   = 11;
constexpr int PROC_ROWS = 10;

namespace cmd {
constexpr int Exit = 100, TopMost = 101, Reset = 102, About = 103;
constexpr int ThemeBase = 110;   // ThemeBase + theme index
constexpr int FreqBase  = 130;   // FreqBase  + index in kRefreshChoices
constexpr int TabDash = 201, TabClean = 202, TabOpt = 203, TabProc = 204;
constexpr int ScanJunk = 210, CleanJunk = 211, OpenTemp = 212, OpenRecycle = 213;
constexpr int TrimRam = 220, FlushDns = 221, PwrHigh = 222, PwrBalanced = 223;
constexpr int OpenTaskMgr = 224, OpenResMon = 225, OpenStartup = 226, OpenPower = 227;
constexpr int ProcKill = 230, ProcBoost = 231, ProcRefresh = 232;
constexpr int Open3DView = 233, LogStart = 234, LogStop = 235;
}  // namespace cmd

constexpr std::array<int, 5> kRefreshChoices = { 100, 250, 500, 1000, 2000 };

}  // namespace ct
