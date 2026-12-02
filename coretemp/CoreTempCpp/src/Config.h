// Config.h - compile-time constants and command ids.
// They are static members of classes (not global variables).
#ifndef CORETEMP_CONFIG_H
#define CORETEMP_CONFIG_H

#include <array>

namespace coretemp {

// Vereiste 36: 36. everything in one or more self-made useful namespace(s)
// Alle klassen zitten in namespace coretemp (met sub-namespaces coretemp::str voor tekst,
// coretemp::gfx voor pixelwiskunde, coretemp::power voor energieprofielen en coretemp::tests voor
// de unit tests). Zo botsen namen als Monitor of Settings nooit met Windows- of Qt-namen. Enkel
// main() staat erbuiten, want die moet globaal zijn.
struct Config {
    static constexpr int kMaxCpus      = 64;   // logical CPUs (limit of one processor group)
    static constexpr int kMaxVolumes   = 8;
    static constexpr int kMaxDrives    = 8;
    static constexpr int kMaxMonitors  = 4;
    static constexpr int kTimerId      = 1;
    static constexpr int kColumnWidth  = 340;
    static constexpr int kThemeCount   = 11;
    static constexpr int kProcessRows  = 10;
    static constexpr int kAlertDefault = 85;   // degrees Celsius
    static constexpr std::array<int, 7> kRefreshChoices = { 1, 50, 100, 250, 500, 1000, 2000 };
};

/* Win32 command ids of menu items and buttons */
struct Cmd {
    static constexpr int Exit = 100, TopMost = 101, Reset = 102, About = 103;
    static constexpr int ThemeBase = 110;   // ThemeBase + theme index
    static constexpr int FreqBase  = 130;   // FreqBase  + index in Config::kRefreshChoices
    static constexpr int TabDash = 201, TabClean = 202, TabOpt = 203, TabProc = 204;
    static constexpr int ScanJunk = 210, CleanJunk = 211, OpenTemp = 212, OpenRecycle = 213;
    static constexpr int TrimRam = 220, FlushDns = 221, PwrHigh = 222, PwrBalanced = 223;
    static constexpr int OpenTaskMgr = 224, OpenResMon = 225, OpenStartup = 226, OpenPower = 227;
    static constexpr int ProcKill = 230, ProcBoost = 231, ProcRefresh = 232;
    static constexpr int ToggleLog = 240;
};

}  // namespace coretemp

#endif  // CORETEMP_CONFIG_H
