// MainWindow_Startup.cpp - MainWindow: construction, backend start-up, monitor enumeration.

#include "core/Platform.h"
#include "ui/MainWindow.h"

namespace ct {

/* ======================================================================
 *  MainWindow: start-up and layout
 * ====================================================================== */
MainWindow::MainWindow(HINSTANCE inst)
    : inst_(inst), exeDir_(executableDirectory()), settings_(exeDir_)
{
}

std::wstring MainWindow::executableDirectory()
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir(path, n);
    size_t slash = dir.find_last_of(L'\\');
    if (slash != std::wstring::npos) dir.resize(slash + 1);
    return dir;
}

void MainWindow::initBackends()
{
    settings_.load();
    renderer_.setTheme(settings_.theme());

    cpu_.init(exeDir_);
    smbios_.read();
    gpu_.init();
    storage_.init();
    system_.init();
    monitors_ = enumerateMonitors();

    /* re-apply the saved power plan on start-up */
    power::apply(settings_.powerPlan());
}

std::vector<MonitorInfo> MainWindow::enumerateMonitors()
{
    std::vector<MonitorInfo> result;
    DISPLAY_DEVICEW dd{};
    dd.cb = sizeof dd;
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0) && static_cast<int>(result.size()) < MAX_MON; ++i) {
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

void MainWindow::openShellTarget(const wchar_t* target, const wchar_t* args)
{
    HINSTANCE r = ShellExecuteW(nullptr, L"open", target, args, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(r) <= 32)
        MessageBoxW(nullptr, L"Windows could not open this tool.", L"Core Temp", MB_OK | MB_ICONINFORMATION);
}

}  // namespace ct
