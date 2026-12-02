// Theme.h - the colour themes of the glass user interface
#ifndef CORETEMP_THEME_H
#define CORETEMP_THEME_H

#include "Config.h"
#include "Platform.h"

#include <array>
#include <cstdint>

namespace coretemp {

struct Theme {
    const wchar_t* name;
    float    bg0[3], bg1[3];      // window gradient top / bottom
    float    border[3];           // group-frame border
    float    fill[3];             // group-frame interior
    float    glow[3];             // ring on the active tab button
    std::uint8_t gl[6][3];            // glossy button / combo gradient stops
    COLORREF cap, capText, capBorder;   // title bar (Windows 11 DWM) + menu bar
    COLORREF txt, title;          // plain text / group titles on the glass
    COLORREF tabOn, tabOff;       // tab button text (active / inactive)

    /* all themes. Function-local static instead of a global variable. */
    static const std::array<Theme, Config::kThemeCount>& all();
};

/* colours the DWM draws for the title bar (Windows 11), taken from the theme */
void applyTitleBarColors(HWND h, const Theme& t);

}  // namespace coretemp

#endif  // CORETEMP_THEME_H
