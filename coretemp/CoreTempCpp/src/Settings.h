// Settings.h - persistent user settings stored in an INI file
#ifndef CORETEMP_SETTINGS_H
#define CORETEMP_SETTINGS_H

#include "Config.h"

#include <cstdint>
#include <string>

namespace coretemp {

class SettingsTestAccess;   // unit tests (see tests/tests.cpp)

class Settings {
public:
    Settings();                                    // uses the folder of the exe
    explicit Settings(std::wstring exeDir);
    Settings(const Settings& other);
    Settings& operator=(const Settings& other) = default;

    // Vereiste 32: 32. useful getters and setters for member variables
    // De leden zijn private; de getters geven leestoegang en de setters controleren de nieuwe
    // waarde (clamp of bereik) en bewaren ze meteen in het INI-bestand, zodat de keuze van thema,
    // verversingssnelheid, energieprofiel en alarmgrens een herstart overleeft.
    int  theme() const        { return theme_; }
    int  refreshMs() const    { return refreshMs_; }
    int  powerPlan() const    { return powerPlan_; }
    bool alwaysOnTop() const  { return alwaysOnTop_; }
    int  alertCelsius() const { return alertCelsius_; }

    Settings& setTheme(int t);
    Settings& setRefreshMs(int ms);
    Settings& setPowerPlan(int plan);
    Settings& setAlwaysOnTop(bool on);
    Settings& setAlertCelsius(int celsius);

    void load();
    void save();

private:
    // Vereiste 35: 35. useful friend function or class
    // De unit tests hebben het (private) INI-pad nodig om te controleren dat het bestand echt
    // geschreven wordt en om het op te ruimen. Een friend-klasse geeft enkel de test toegang, niet
    // het hele programma.
    friend class SettingsTestAccess;

    static void write(const wchar_t* key, int value, const wchar_t* ini);
    const std::wstring& path();

    std::wstring exeDir_;
    std::wstring ini_;
    // Vereiste 37: 37. 2 useful unsigned chars or other better usage of memory efficient type
    // De themaindex is 0..10, dus één byte (uint8_t) volstaat in plaats van een int van 4 bytes.
    std::uint8_t theme_;
    int          refreshMs_;
    int          powerPlan_;
    bool         alwaysOnTop_;
    int          alertCelsius_;
};

}  // namespace coretemp

#endif  // CORETEMP_SETTINGS_H
