#include "MainWindow.h"

#include "CpuMonitor.h"
#include "GpuMonitor.h"
#include "StorageMonitor.h"
#include "StringUtil.h"

#include <algorithm>

namespace coretemp {

std::vector<MonitorInfo> MainWindow::enumerateDisplays()
{
    std::vector<MonitorInfo> result;
    DISPLAY_DEVICEW dd{};
    dd.cb = sizeof dd;
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0) && static_cast<int>(result.size()) < Config::kMaxMonitors; ++i) {
        if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;
        DEVMODEW dm{};
        dm.dmSize = sizeof dm;
        if (!EnumDisplaySettingsW(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm)) continue;
        MonitorInfo m;
        m.name = str::format(L"Display %d (%ls)", static_cast<int>(result.size()) + 1,
                             dd.DeviceString[0] ? dd.DeviceString : dd.DeviceName);
        m.resolution = str::format(L"%lux%lu @ %luHz", dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency);
        m.depth = str::format(L"%lubpp (%lu-bit)", dm.dmBitsPerPel, dm.dmBitsPerPel);
        m.info = (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) ? L"Primary" : L"Active";
        result.push_back(std::move(m));
    }
    return result;
}

HWND MainWindow::makeControl(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                             Kind kind, Page page, int id)
{
    ControlMeta meta;
    meta.kind = kind;
    meta.center = (style & 0xF) == SS_CENTER;
    meta.vcenter = (style & SS_CENTERIMAGE) != 0;
    meta.page = page;

    if (wcscmp(cls, L"STATIC") == 0)      style = (style & ~0x0FUL) | SS_OWNERDRAW;
    else if (wcscmp(cls, L"BUTTON") == 0) style = (style & ~0x0FUL) | BS_OWNERDRAW;

    const bool visible = (page == Page::All || page == Page::Dash);
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | (visible ? WS_VISIBLE : 0) | style,
                             x + columnOffset_, y, w, h, hwnd_, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), inst_, nullptr);

    SetWindowLongPtrW(c, GWLP_USERDATA, meta.pack());
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_.get()), TRUE);
    if (wcscmp(cls, L"COMBOBOX") == 0) {
        auto old = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(c, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&MainWindow::comboProc)));
        if (!comboOldProc_) comboOldProc_ = old;
    }
    return c;
}

HWND MainWindow::makeText(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, Page page)
{
    return makeControl(cls, text, style, x, y, w, h, Kind::Text, page, 0);
}

void MainWindow::label(const std::wstring& text, int x, int y, int w, bool center, Page page)
{
    const bool header = center && (text == L"Min." || text == L"Max." || text == L"Power:");
    makeControl(L"STATIC", text.c_str(), SS_CENTERIMAGE | (center ? SS_CENTER : SS_LEFT), x, y, w, 21,
                header ? Kind::Head : Kind::Label, page, 0);
}

void MainWindow::value(Field& f, int x, int y, int w, bool center, Page page, Kind kind)
{
    f.attach(makeControl(L"STATIC", L"", SS_CENTERIMAGE | (center ? SS_CENTER : SS_LEFT), x, y, w, 21, kind, page, 0));
}

int MainWindow::group(const std::wstring& title, int y, int rows, int extra, Page page)
{
    const int h = 18 + rows * 22 + 4 + extra;
    renderer_.addGroup(4 + columnOffset_, y, 330, h, title, page);
    return h;
}

void MainWindow::row1(const wchar_t* lb, Field& f, int y, Page page)
{
    label(lb, 10, y, 62, false, page);
    value(f, 74, y, 254, false, page);
}

void MainWindow::row2(const wchar_t* l1, Field& f1, const wchar_t* l2, Field& f2, int y, Page page)
{
    label(l1, 10, y, 62, false, page);   value(f1, 74, y, 106, false, page);
    label(l2, 184, y, 70, false, page);  value(f2, 258, y, 70, false, page);
}

void MainWindow::row3(const std::wstring& lb, Field& f, Field& load, int y, Page page, Kind loadKind)
{
    label(lb, 10, y, 62, false, page);
    value(f, 74, y, 180, false, page);
    value(load, 258, y, 70, true, page, loadKind);
}

void MainWindow::button(const wchar_t* text, int x, int y, int w, int h, Page page, int id)
{
    makeControl(L"BUTTON", text, BS_PUSHBUTTON, x, y, w, h, Kind::Head, page, id);
}

int MainWindow::buildTempTable(int y, size_t rows, const wchar_t* prefix, TempTable& t, int extra)
{
    const Page P = Page::Dash;
    t.current.assign(rows, Field{});
    t.min.assign(rows, Field{});
    t.max.assign(rows, Field{});
    t.power.assign(rows, Field{});

    const int h = group(L"Temperature Readings", y, 1 + static_cast<int>(rows), extra, P);
    int ry = y + 16;
    label(L"Tj. Max:", 10, ry, 62, false, P);
    value(t.tjMax, 74, ry, 66, true, P);
    label(L"Min.", 144, ry, 56, true, P);
    label(L"Max.", 204, ry, 56, true, P);
    label(L"Power:", 264, ry, 64, true, P);
    ry += 22;
    for (size_t i = 0; i < rows; ++i) {
        label(str::format(L"%ls:", prefix), 10, ry, 62, false, P);
        value(t.current[i], 74, ry, 66, true, P);
        value(t.min[i], 144, ry, 56, true, P);
        value(t.max[i], 204, ry, 56, true, P);
        value(t.power[i], 264, ry, 64, true, P);
        ry += 22;
    }
    return h;
}

int MainWindow::buildCpuColumn()
{
    const Page P = Page::Dash;
    columnOffset_ = 0;
    const int cores = monitors_.cpu().coreCount();
    cpuUi_.freq.assign(static_cast<size_t>(cores), Field{});
    cpuUi_.load.assign(static_cast<size_t>(cores), Field{});

    int y = 42;
    makeText(L"STATIC", L"Select CPU:", SS_LEFT | SS_CENTERIMAGE, 6, y, 68, 21, P);
    HWND cb = makeText(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_DISABLED | WS_VSCROLL, 76, y, 106, 100, P);
    SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Processor"));
    SendMessageW(cb, CB_SETCURSEL, 0, 0);

    label(str::format(L"%d", cores), 188, y, 24, true, P);
    makeText(L"STATIC", L"Core(s)", SS_LEFT | SS_CENTERIMAGE, 215, y, 42, 21, P);
    label(str::format(L"%d", monitors_.cpu().threadCount()), 260, y, 24, true, P);
    makeText(L"STATIC", L"Thread(s)", SS_LEFT | SS_CENTERIMAGE, 287, y, 50, 21, P);

    const int g1y = y + 30;
    const int g1h = group(L"Processor Information", g1y, 2 + cores + 3, 0, P);
    int ry = g1y + 16;
    label(L"Model:", 10, ry, 62, false, P);    value(cpuUi_.model, 74, ry, 254, false, P);  ry += 22;
    label(L"Platform:", 10, ry, 62, false, P); value(cpuUi_.platform, 74, ry, 180, false, P);
    label(L"Load", 258, ry, 70, true, P);      ry += 22;
    for (int i = 0; i < cores; ++i) {
        row3(str::format(L"Freq #%d:", i), cpuUi_.freq[static_cast<size_t>(i)], cpuUi_.load[static_cast<size_t>(i)], ry, P);
        ry += 22;
    }
    row2(L"VID:", cpuUi_.vid, L"Cache:", cpuUi_.cache, ry, P);                    ry += 22;
    row2(L"Revision:", cpuUi_.revision, L"Lithography:", cpuUi_.lithography, ry, P); ry += 22;
    row2(L"CPUID:", cpuUi_.cpuid, L"Pkg power:", cpuUi_.pkgPower, ry, P);

    const size_t ntemp = monitors_.cpu().temps().size();
    const int g2y = g1y + g1h + 8;
    const int g2h = buildTempTable(g2y, ntemp, L"CPU", cpuUi_.temps, 28);
    cpuUi_.status = makeText(L"STATIC", monitors_.cpu().status().c_str(), SS_LEFT, 10,
                             g2y + 18 + (1 + static_cast<int>(ntemp)) * 22 + 2, 316, 22, P);

    /* display monitors */
    const int g3y = g2y + g2h + 8;
    const int monCount = std::max(static_cast<int>(displays_.size()), 1);
    const int g3h = group(L"Display Monitors", g3y, monCount * 2, 0, P);
    ry = g3y + 16;
    for (int i = 0; i < monCount; ++i) {
        const size_t k = static_cast<size_t>(i);
        label(L"Monitor:", 10, ry, 62, false, P);
        value(cpuUi_.monName[k], 74, ry, 254, false, P);    ry += 22;
        label(L"Specs:", 10, ry, 62, false, P);
        value(cpuUi_.monRes[k], 74, ry, 110, false, P);
        value(cpuUi_.monDepth[k], 188, ry, 70, true, P);
        value(cpuUi_.monInfo[k], 262, ry, 66, true, P);     ry += 22;
    }
    return g3y + g3h + 8;
}

int MainWindow::buildGpuColumn()
{
    const Page P = Page::Dash;
    columnOffset_ = Config::kColumnWidth;
    const GpuStats& g = monitors_.gpu().stats();

    int y = 42;
    makeText(L"STATIC", L"Select GPU:", SS_LEFT | SS_CENTERIMAGE, 6, y, 68, 21, P);
    HWND cb = makeText(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_DISABLED | WS_VSCROLL, 76, y, 252, 100, P);
    SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(g.found ? g.name.c_str() : L"No GPU found"));
    SendMessageW(cb, CB_SETCURSEL, 0, 0);

    const int g1y = y + 30;
    const int g1h = group(L"Graphics Card", g1y, 10, 0, P);
    int ry = g1y + 16;
    row1(L"Model:", gpuUi_.name, ry, P);                                       ry += 22;
    row2(L"Driver:", gpuUi_.driver, L"Vendor:", gpuUi_.vendor, ry, P);          ry += 22;
    label(L"VRAM:", 10, ry, 62, false, P); value(gpuUi_.vram, 74, ry, 180, false, P);
    label(L"Load", 258, ry, 70, true, P);                                       ry += 22;
    row3(L"Core:", gpuUi_.core, gpuUi_.coreLoad, ry, P);                        ry += 22;
    row3(L"Memory:", gpuUi_.mem, gpuUi_.memLoad, ry, P);                        ry += 22;
    row1(L"VRAM use:", gpuUi_.vramUse, ry, P);                                  ry += 22;
    row2(L"Fan:", gpuUi_.fan, L"Power:", gpuUi_.power, ry, P);                  ry += 22;
    row2(L"VRAM free:", gpuUi_.vramFree, L"Pwr limit:", gpuUi_.powerLimit, ry, P); ry += 22;
    row1(L"PCIe link:", gpuUi_.pcie, ry, P);                                    ry += 22;
    row1(L"PCIe traffic:", gpuUi_.pcieRate, ry, P);

    const int g2y = g1y + g1h + 8;
    const int g2h = buildTempTable(g2y, 1, L"GPU", gpuUi_.temps, 28);
    gpuUi_.note = makeText(L"STATIC", L"", SS_LEFT, 10, g2y + 18 + 2 * 22 + 2, 316, 22, P);

    const int g3y = g2y + g2h + 8;
    const int g3h = group(L"Memory", g3y, 7, 0, P);
    ry = g3y + 16;
    row2(L"Type:", gpuUi_.ramType, L"Modules:", gpuUi_.ramModules, ry, P);       ry += 22;
    label(L"Total:", 10, ry, 62, false, P); value(gpuUi_.ramTotal, 74, ry, 180, false, P);
    label(L"Load", 258, ry, 70, true, P);                                        ry += 22;
    row3(L"In use:", gpuUi_.ramUse, gpuUi_.ramUsePc, ry, P, Kind::BarBlue);      ry += 22;
    row3(L"Available:", gpuUi_.ramAvail, gpuUi_.ramAvailPc, ry, P, Kind::BarGreen); ry += 22;
    row2(L"Cached:", gpuUi_.ramCache, L"Page file:", gpuUi_.ramPage, ry, P);     ry += 22;
    row3(L"Commit:", gpuUi_.ramCommit, gpuUi_.ramCommitPc, ry, P, Kind::BarBlue); ry += 22;
    label(L"Procs:", 10, ry, 62, false, P);    value(gpuUi_.procs, 74, ry, 50, true, P);
    label(L"Threads:", 128, ry, 56, false, P); value(gpuUi_.threads, 186, ry, 56, true, P);
    label(L"Handles:", 246, ry, 40, false, P); value(gpuUi_.handles, 288, ry, 40, true, P);
    return g3y + g3h + 8;
}

int MainWindow::buildStorageColumn()
{
    const Page P = Page::Dash;
    columnOffset_ = Config::kColumnWidth * 2;
    const auto& vols = monitors_.storage().volumes();
    const auto& drvs = monitors_.storage().drives();

    int y = 42;
    makeText(L"STATIC", L"Computer:", SS_LEFT | SS_CENTERIMAGE, 6, y, 68, 21, P);
    value(storageUi_.computer, 76, y, 252, false, P);

    const int g1y = y + 30;
    const int g1h = group(L"Volumes", g1y, 1 + std::max(static_cast<int>(vols.size()), 1), 0, P);
    int ry = g1y + 16;
    label(L"Volume:", 10, ry, 62, false, P);
    label(L"Used / Total", 74, ry, 180, false, P);
    label(L"Used", 258, ry, 70, true, P);
    ry += 22;
    for (size_t i = 0; i < vols.size(); ++i) {
        label(vols[i].letter, 10, ry, 62, false, P);
        value(storageUi_.vol[i], 74, ry, 180, false, P);
        value(storageUi_.volPc[i], 258, ry, 70, true, P, Kind::Orb);
        ry += 22;
    }

    const int g2y = g1y + g1h + 8;
    const int g2h = group(L"Physical Drives", g2y, std::max(static_cast<int>(drvs.size()), 1) * 2, 0, P);
    ry = g2y + 16;
    for (size_t i = 0; i < drvs.size(); ++i) {
        row1(str::format(L"Disk %d:", drvs[i].index).c_str(), storageUi_.model[i], ry, P);   ry += 22;
        row2(L"Temp:", storageUi_.temp[i], L"Wear:", storageUi_.wear[i], ry, P);            ry += 22;
    }

    const int g3y = g2y + g2h + 8;
    const int g3h = group(L"Disk Activity", g3y, 3, 0, P);
    ry = g3y + 16;
    row2(L"Read:", storageUi_.read, L"Write:", storageUi_.write, ry, P);                  ry += 22;
    row2(L"Active:", storageUi_.active, L"Latency:", storageUi_.latency, ry, P);          ry += 22;
    row2(L"Read IOPS:", storageUi_.iopsRead, L"Write IOPS:", storageUi_.iopsWrite, ry, P);

    const int g4y = g3y + g3h + 8;
    const int g4h = group(L"Network", g4y, 2, 0, P);
    ry = g4y + 16;
    row2(L"Down:", storageUi_.down, L"Up:", storageUi_.up, ry, P);                        ry += 22;
    row2(L"Tot. Down:", storageUi_.totalDown, L"Tot. Up:", storageUi_.totalUp, ry, P);

    const int g5y = g4y + g4h + 8;
    const int g5h = group(L"System", g5y, 5, 0, P);
    ry = g5y + 16;
    row1(L"Board:", storageUi_.board, ry, P);   ry += 22;
    row1(L"BIOS:", storageUi_.bios, ry, P);     ry += 22;
    row1(L"OS:", storageUi_.os, ry, P);         ry += 22;
    row1(L"Uptime:", storageUi_.uptime, ry, P); ry += 22;
    row2(L"Power:", storageUi_.power, L"Battery:", storageUi_.battery, ry, P);
    return g5y + g5h + 8;
}

void MainWindow::buildCleanerPage()
{
    const Page P = Page::Clean;
    columnOffset_ = 0;
    const int g1y = 42;
    group(L"System Junk File Cleaner", g1y, 9, 0, P);
    int ry = g1y + 20;

    button(L"Scan Junk Files", 10, ry, 150, 26, P, Cmd::ScanJunk);
    button(L"Clean Junk Files", 170, ry, 155, 26, P, Cmd::CleanJunk);
    ry += 32;
    button(L"Open Temp Folder", 10, ry, 150, 24, P, Cmd::OpenTemp);
    button(L"Open Recycle Bin", 170, ry, 155, 24, P, Cmd::OpenRecycle);
    ry += 30;

    row1(L"Junk Scanned:", cleanerUi_.scanned, ry, P);                                    ry += 22;
    row2(L"User Temp:", cleanerUi_.userTemp, L"Windows:", cleanerUi_.windowsTemp, ry, P); ry += 22;
    row2(L"Prefetch:", cleanerUi_.prefetch, L"Recycle:", cleanerUi_.recycle, ry, P);      ry += 22;
    row1(L"Files Found:", cleanerUi_.fileCount, ry, P);                                   ry += 22;
    row1(L"Space Freed:", cleanerUi_.freed, ry, P);                                       ry += 22;
    row1(L"Clean Status:", cleanerUi_.status, ry, P);
}

void MainWindow::buildOptimizerPage()
{
    const Page P = Page::Opt;
    columnOffset_ = Config::kColumnWidth;
    const int g1y = 42;
    group(L"System Performance Optimizer", g1y, 7, 0, P);
    int ry = g1y + 20;

    button(L"Flush RAM Working Sets", 10, ry, 310, 26, P, Cmd::TrimRam);
    ry += 30;
    row1(L"RAM Status:", optimizerUi_.ramStatus, ry, P);   ry += 28;

    button(L"Flush DNS Resolver Cache", 10, ry, 310, 26, P, Cmd::FlushDns);
    ry += 30;
    row1(L"DNS Status:", optimizerUi_.dnsStatus, ry, P);   ry += 28;

    button(L"High Performance Power Plan", 10, ry, 150, 26, P, Cmd::PwrHigh);
    button(L"Balanced Power Plan", 170, ry, 150, 26, P, Cmd::PwrBalanced);
    ry += 30;
    row1(L"Power Plan:", optimizerUi_.powerStatus, ry, P);

    const int g2y = 240;
    group(L"Live Performance Snapshot", g2y, 4, 0, P);
    ry = g2y + 16;
    row2(L"CPU load:", optimizerUi_.cpuLoad, L"Disk:", optimizerUi_.diskLoad, ry, P);  ry += 22;
    row1(L"RAM in use:", optimizerUi_.ramLoad, ry, P);                                  ry += 22;
    row1(L"Network:", optimizerUi_.netRate, ry, P);

    const int g3y = 360;
    group(L"Windows Tools", g3y, 3, 0, P);
    button(L"Task Manager", 10, g3y + 20, 150, 24, P, Cmd::OpenTaskMgr);
    button(L"Resource Monitor", 170, g3y + 20, 150, 24, P, Cmd::OpenResMon);
    button(L"Startup Apps", 10, g3y + 50, 150, 24, P, Cmd::OpenStartup);
    button(L"Power Options", 170, g3y + 50, 150, 24, P, Cmd::OpenPower);
}

void MainWindow::buildProcessPage()
{
    const Page P = Page::Proc;
    columnOffset_ = Config::kColumnWidth * 2;
    const int g1y = 42;
    group(L"Top Processes (by Memory)", g1y, 13, 0, P);
    int ry = g1y + 18;

    label(L"PID", 10, ry, 40, false, P);
    label(L"Process Name", 54, ry, 150, false, P);
    label(L"Memory", 208, ry, 70, true, P);
    label(L"Threads", 282, ry, 46, true, P);
    ry += 22;

    for (size_t i = 0; i < Config::kProcessRows; ++i) {
        value(processUi_.pid[i], 10, ry, 40, true, P);
        value(processUi_.name[i], 54, ry, 150, false, P);
        value(processUi_.memory[i], 208, ry, 70, true, P);
        value(processUi_.threads[i], 282, ry, 46, true, P);
        ry += 22;
    }

    button(L"Refresh", 10, ry + 4, 75, 24, P, Cmd::ProcRefresh);
    button(L"End Top", 90, ry + 4, 75, 24, P, Cmd::ProcKill);
    button(L"Boost", 170, ry + 4, 75, 24, P, Cmd::ProcBoost);
    button(L"Task Manager", 250, ry + 4, 78, 24, P, Cmd::OpenTaskMgr);
}

}  // namespace ct

namespace ct {

}  // namespace coretemp
