#include "Settings.h"

#include "StringUtil.h"
#include "WinUtil.h"

#include <algorithm>

namespace coretemp {

// Vereiste 26: 26. constructor forwarding
// De standaardconstructor stuurt door naar de geparametriseerde constructor met de map van de exe:
// de beginwaarden staan op één plaats.
Settings::Settings() : Settings(executableDirectory()) {}

// Vereiste 22: 22. at least 2 parameterized constructors
// Geparametriseerde constructor: neemt de map waarin het INI-bestand komt (de unit tests geven een
// tijdelijke map mee, de applicatie de map van de exe).
// Vereiste 25: 25. member initialization in constructors (the stuff behind a colon)
// Ledeninitialisatie achter de dubbelepunt: alle leden krijgen meteen hun beginwaarde (thema 0,
// 1000 ms, alarm 85 °C) in plaats van eerst standaard aangemaakt en dan toegewezen te worden;
// std::move(exeDir) verplaatst de string zonder kopie.
Settings::Settings(std::wstring exeDir)
    : exeDir_(std::move(exeDir)), ini_(), theme_(0), refreshMs_(1000), powerPlan_(0),
      alwaysOnTop_(false), alertCelsius_(Config::kAlertDefault)
{
}

// Vereiste 23: 23. at least 2 copy constructors
// Kopieerconstructor van Settings: de unit test controleert dat een kopie dezelfde waarden heeft.
// Handig om instellingen te kopiëren zonder het INI-bestand opnieuw te lezen.
Settings::Settings(const Settings& other)
    : exeDir_(other.exeDir_), ini_(other.ini_), theme_(other.theme_), refreshMs_(other.refreshMs_),
      powerPlan_(other.powerPlan_), alwaysOnTop_(other.alwaysOnTop_), alertCelsius_(other.alertCelsius_)
{
}

// Vereiste 28: 28. useful usage of "this" (if the code does not work without it)
// De setters geven *this terug zodat je ze kan aaneenschakelen:
// settings.setTheme(3).setRefreshMs(500). Zonder this kan een setter het object waarop hij werd
// aangeroepen niet teruggeven.
Settings& Settings::setTheme(int t)
{
    theme_ = static_cast<std::uint8_t>((t < 0 || t >= Config::kThemeCount) ? 0 : t);
    save();
    return *this;
}

Settings& Settings::setRefreshMs(int ms)
{
    refreshMs_ = std::clamp(ms, 1, 2000);
    save();
    return *this;
}

Settings& Settings::setPowerPlan(int plan)
{
    powerPlan_ = (plan == 1) ? 1 : 0;
    save();
    return *this;
}

Settings& Settings::setAlwaysOnTop(bool on)
{
    alwaysOnTop_ = on;
    save();
    return *this;
}

Settings& Settings::setAlertCelsius(int celsius)
{
    alertCelsius_ = std::clamp(celsius, 40, 120);
    save();
    return *this;
}

void Settings::load()
{
    const wchar_t* ini = path().c_str();
    const int theme = static_cast<int>(GetPrivateProfileIntW(L"Settings", L"Theme", 0, ini));
    theme_ = static_cast<std::uint8_t>((theme < 0 || theme >= Config::kThemeCount) ? 0 : theme);
    refreshMs_ = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Settings", L"RefreshMs", 1000, ini)), 1, 2000);
    powerPlan_ = static_cast<int>(GetPrivateProfileIntW(L"Settings", L"PowerPlan", 0, ini)) == 1 ? 1 : 0;
    alwaysOnTop_ = GetPrivateProfileIntW(L"Settings", L"AlwaysOnTop", 0, ini) != 0;
    alertCelsius_ = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Settings", L"AlertCelsius", Config::kAlertDefault, ini)), 40, 120);
}

void Settings::save()
{
    const wchar_t* ini = path().c_str();
    write(L"Theme", theme_, ini);
    write(L"RefreshMs", refreshMs_, ini);
    write(L"PowerPlan", powerPlan_, ini);
    write(L"AlwaysOnTop", alwaysOnTop_ ? 1 : 0, ini);
    write(L"AlertCelsius", alertCelsius_, ini);
}

void Settings::write(const wchar_t* key, int value, const wchar_t* ini)
{
    WritePrivateProfileStringW(L"Settings", key, str::format(L"%d", value).c_str(), ini);
}

/* Settings live next to the exe. If that folder is not writable
 * (e.g. Program Files) fall back to %APPDATA%\CoreTemp\coretemp.ini. */
const std::wstring& Settings::path()
{
    if (!ini_.empty()) return ini_;
    const std::wstring local = exeDir_ + L"coretemp.ini";
    auto h = makeHandle(CreateFileW(local.c_str(), GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (h) {
        ini_ = local;
    } else {
        wchar_t appdata[MAX_PATH];
        if (GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH) > 0) {
            const std::wstring dir = std::wstring(appdata) + L"\\CoreTemp";
            CreateDirectoryW(dir.c_str(), nullptr);
            ini_ = dir + L"\\coretemp.ini";
        } else {
            ini_ = local;
        }
    }
    return ini_;
}

}  // namespace coretemp
