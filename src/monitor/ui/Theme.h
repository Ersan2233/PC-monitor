#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// Theme.h - Colour themes and the DWM title-bar colour helper.

#include "core/Platform.h"
#include "core/Constants.h"
#include "core/Win32Handles.h"

namespace ct {

/* ======================================================================
 *  Themes: every colour that depends on the selected theme.
 *  Add a new theme by appending one row here (+ one menu item + NTHEMES).
 * ====================================================================== */
struct Theme {
    const wchar_t* name;
    float    bg0[3], bg1[3];      // window gradient top / bottom
    float    border[3];           // group-frame border
    float    fill[3];             // group-frame interior
    float    glow[3];             // ring on the active tab button
    int      gl[6][3];            // glossy button / combo gradient stops
    COLORREF cap, capText, capBorder;   // title bar (Windows 11 DWM) + menu bar
    COLORREF txt, title;          // plain text / group titles on the glass
    COLORREF tabOn, tabOff;       // tab button text (active / inactive)
};

inline const std::array<Theme, NTHEMES> kThemes = {{
 /* 0 Blue */
 { L"Blue", {36,72,108}, {28,63,99}, {96,130,162}, {43,86,130}, {100,220,255},
   {{150,178,206},{100,128,154},{42,68,92},{38,64,88},{50,86,118},{92,126,158}},
   RGB(40,82,122), RGB(235,250,255), RGB(96,130,162),
   RGB(205,243,255), RGB(235,250,255), RGB(235,250,255), RGB(200,215,230) },
 /* 1 Red */
 { L"Red", {105,28,32}, {75,18,22}, {190,80,90}, {126,34,38}, {255,100,110},
   {{210,130,130},{160,80,80},{90,32,32},{85,28,28},{115,40,40},{160,75,75}},
   RGB(105,28,32), RGB(235,250,255), RGB(190,80,90),
   RGB(205,243,255), RGB(235,250,255), RGB(235,250,255), RGB(200,215,230) },
 /* 2 Green */
 { L"Green", {24,85,45}, {18,65,34}, {80,180,110}, {29,102,54}, {100,255,150},
   {{130,210,150},{80,160,100},{32,90,50},{28,85,45},{40,115,60},{75,160,95}},
   RGB(24,85,45), RGB(235,250,255), RGB(80,180,110),
   RGB(205,243,255), RGB(235,250,255), RGB(235,250,255), RGB(200,215,230) },
 /* 3 Yellow */
 { L"Yellow", {110,82,20}, {80,58,12}, {210,165,50}, {132,98,24}, {255,220,80},
   {{210,190,120},{160,140,70},{90,75,25},{85,70,20},{115,95,30},{160,135,55}},
   RGB(110,82,20), RGB(235,250,255), RGB(210,165,50),
   RGB(205,243,255), RGB(235,250,255), RGB(235,250,255), RGB(200,215,230) },
 /* 4 Purple */
 { L"Purple", {74,40,112}, {50,26,82}, {170,120,220}, {89,48,134}, {215,155,255},
   {{190,150,225},{140,100,180},{70,40,100},{64,36,92},{90,56,128},{135,100,175}},
   RGB(74,40,112), RGB(245,238,255), RGB(170,120,220),
   RGB(232,222,252), RGB(245,238,255), RGB(245,238,255), RGB(214,200,236) },
 /* 5 Brown */
 { L"Brown", {92,58,34}, {62,38,22}, {190,140,95}, {110,70,41}, {240,180,120},
   {{205,165,130},{150,110,80},{82,52,30},{76,48,28},{106,68,40},{150,108,75}},
   RGB(92,58,34), RGB(255,244,230), RGB(190,140,95),
   RGB(250,232,212), RGB(255,244,230), RGB(255,244,230), RGB(226,206,184) },
 /* 6 White (light background, dark text; cells/buttons stay dark for contrast) */
 { L"White", {238,242,248}, {206,213,224}, {128,140,160}, {250,251,254}, {40,120,220},
   {{172,182,198},{122,132,150},{72,82,100},{66,76,94},{88,100,120},{130,142,162}},
   RGB(226,231,239), RGB(30,40,56), RGB(150,160,178),
   RGB(26,38,58), RGB(24,40,70), RGB(255,255,255), RGB(226,232,242) },
 /* 7 Black */
 { L"Black", {30,30,35}, {9,9,11}, {118,122,134}, {38,38,45}, {215,222,240},
   {{124,130,142},{84,88,98},{36,38,44},{32,34,40},{48,52,60},{84,88,98}},
   RGB(20,20,24), RGB(235,240,246), RGB(90,92,102),
   RGB(205,210,222), RGB(235,238,246), RGB(240,244,250), RGB(176,182,196) },
 /* 8 Teal */
 { L"Teal", {20,91,96}, {12,61,67}, {92,192,194}, {25,105,111}, {110,245,238},
   {{145,205,204},{92,155,157},{28,83,88},{24,76,81},{36,105,110},{82,155,158}},
   RGB(20,91,96), RGB(238,255,253), RGB(92,192,194),
   RGB(206,250,247), RGB(238,255,253), RGB(238,255,253), RGB(190,224,222) },
 /* 9 Orange */
 { L"Orange", {116,58,21}, {78,34,12}, {220,145,82}, {133,65,24}, {255,184,104},
   {{220,170,125},{170,115,76},{92,48,24},{84,42,18},{118,60,27},{168,105,66}},
   RGB(116,58,21), RGB(255,246,235), RGB(220,145,82),
   RGB(255,228,205), RGB(255,246,235), RGB(255,246,235), RGB(232,208,184) },
 /* 10 Pink */
 { L"Pink", {105,43,76}, {68,25,49}, {210,120,164}, {124,48,89}, {255,145,200},
   {{210,150,180},{160,100,130},{82,40,62},{76,34,56},{110,50,82},{158,92,124}},
   RGB(105,43,76), RGB(255,240,248), RGB(210,120,164),
   RGB(255,220,238), RGB(255,240,248), RGB(255,240,248), RGB(226,194,214) },
}};

/* colours the DWM draws for the title bar (Windows 11), taken from the theme */
inline void applyTitleBarColors(HWND h, const Theme& t)
{
    using DwmSetAttr = HRESULT (WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    Library dwm;
    if (!dwm.load(L"dwmapi.dll")) return;
    auto set = dwm.proc<DwmSetAttr>("DwmSetWindowAttribute");
    if (!set) return;
    COLORREF cap = t.cap, txt = t.capText, border = t.capBorder;
    set(h, 35, &cap, sizeof cap);       // DWMWA_CAPTION_COLOR
    set(h, 36, &txt, sizeof txt);       // DWMWA_TEXT_COLOR
    set(h, 34, &border, sizeof border); // DWMWA_BORDER_COLOR
}

}  // namespace ct
