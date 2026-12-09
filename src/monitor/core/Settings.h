#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// Settings.h - Persistent user settings (INI file) with validated getters/setters.

#include "core/Platform.h"
#include "core/Constants.h"
#include "core/StringUtils.h"
#include "core/Win32Handles.h"

namespace ct {

/* ======================================================================
 *  Settings (INI file next to the exe, fallback to %APPDATA%)
 * ====================================================================== */
// Vereiste 3: useful and correct encapsulation (explain why)
// Vereiste 32: useful getters and setters for member variables
// Settings keeps values private and exposes validated getters/setters; callers
// cannot silently store an invalid theme or refresh interval.
class Settings {
public:
    explicit Settings(std::wstring exeDir) : exeDir_(std::move(exeDir)) {}

    int  theme() const        { return theme_; }
    int  refreshMs() const    { return refreshMs_; }
    int  powerPlan() const    { return powerPlan_; }
    bool alwaysOnTop() const  { return alwaysOnTop_; }

    void setTheme(int t)         { theme_ = (t < 0 || t >= NTHEMES) ? 0 : t; save(); }
    void setRefreshMs(int ms)    { refreshMs_ = std::clamp(ms, 100, 2000); save(); }
    void setPowerPlan(int plan)  { powerPlan_ = plan; save(); }
    void setAlwaysOnTop(bool on) { alwaysOnTop_ = on; save(); }

    void load()
    {
        const wchar_t* ini = path().c_str();
        theme_       = static_cast<int>(GetPrivateProfileIntW(L"Settings", L"Theme", 0, ini));
        refreshMs_   = static_cast<int>(GetPrivateProfileIntW(L"Settings", L"RefreshMs", 500, ini));
        powerPlan_   = static_cast<int>(GetPrivateProfileIntW(L"Settings", L"PowerPlan", 0, ini));
        alwaysOnTop_ = GetPrivateProfileIntW(L"Settings", L"AlwaysOnTop", 0, ini) != 0;
        if (theme_ < 0 || theme_ >= NTHEMES) theme_ = 0;
        refreshMs_ = std::clamp(refreshMs_, 100, 2000);
    }

    void save()
    {
        const wchar_t* ini = path().c_str();
        write(L"Theme", theme_, ini);
        write(L"RefreshMs", refreshMs_, ini);
        write(L"PowerPlan", powerPlan_, ini);
        write(L"AlwaysOnTop", alwaysOnTop_ ? 1 : 0, ini);
    }

private:
    static void write(const wchar_t* key, int value, const wchar_t* ini)
    {
        WritePrivateProfileStringW(L"Settings", key, str::format(L"%d", value).c_str(), ini);
    }

    /* Settings live next to the exe. If that folder is not writable
     * (e.g. Program Files) fall back to %APPDATA%\CoreTemp\coretemp.ini. */
    const std::wstring& path()
    {
        if (!ini_.empty()) return ini_;
        std::wstring local = exeDir_ + L"coretemp.ini";
        auto h = makeHandle(CreateFileW(local.c_str(), GENERIC_READ | GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (h) {
            ini_ = local;
        } else {
            wchar_t appdata[MAX_PATH];
            if (GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH) > 0) {
                std::wstring dir = std::wstring(appdata) + L"\\CoreTemp";
                CreateDirectoryW(dir.c_str(), nullptr);
                ini_ = dir + L"\\coretemp.ini";
            } else {
                ini_ = local;
            }
        }
        return ini_;
    }

    std::wstring exeDir_, ini_;
    int  theme_ = 0;
    int  refreshMs_ = 500;
    int  powerPlan_ = 0;
    bool alwaysOnTop_ = false;
};

}  // namespace ct
