// MainWindow_Theme.cpp - MainWindow: page switching, themes, menus and refresh-rate handling.

#include "core/Platform.h"
#include "ui/MainWindow.h"

namespace ct {

/* ======================================================================
 *  MainWindow: pages, themes, menus
 * ====================================================================== */
void MainWindow::switchPage(Page p)
{
    renderer_.setPage(p);
    renderer_.invalidateBackground();
    for (HWND child = GetWindow(hwnd_, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        const ControlMeta meta = ControlMeta::unpack(GetWindowLongPtrW(child, GWLP_USERDATA));
        const int id = GetDlgCtrlID(child);
        const bool isTab = id >= cmd::TabDash && id <= cmd::TabProc;
        const bool show = isTab || meta.page == Page::All || meta.page == p;
        ShowWindow(child, show ? SW_SHOW : SW_HIDE);
    }
    renderer_.ensureBackground(hwnd_);
    /* children are owner-drawn and clipped: they must be invalidated explicitly */
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void MainWindow::applyMenuBarTheme()
{
    HBRUSH next = CreateSolidBrush(renderer_.theme().cap);
    if (!next) return;
    if (menuBar_) {
        MENUINFO mi{};
        mi.cbSize = sizeof mi;
        mi.fMask = MIM_BACKGROUND;
        mi.hbrBack = next;
        if (!SetMenuInfo(menuBar_, &mi)) { DeleteObject(next); return; }
    }
    menuBrush_.reset(next);   // frees the previous brush
    if (hwnd_) DrawMenuBar(hwnd_);
}

void MainWindow::syncMenus()
{
    if (themeMenu_)
        CheckMenuRadioItem(themeMenu_, cmd::ThemeBase, cmd::ThemeBase + NTHEMES - 1,
                           cmd::ThemeBase + settings_.theme(), MF_BYCOMMAND);
    if (refreshMenu_) {
        for (size_t i = 0; i < kRefreshChoices.size(); ++i) {
            if (kRefreshChoices[i] == settings_.refreshMs()) {
                CheckMenuRadioItem(refreshMenu_, cmd::FreqBase, cmd::FreqBase + static_cast<int>(kRefreshChoices.size()) - 1,
                                   cmd::FreqBase + static_cast<int>(i), MF_BYCOMMAND);
                break;
            }
        }
    }
}

void MainWindow::applyTheme(int t)
{
    settings_.setTheme(t);                       // also saves it to the INI
    renderer_.setTheme(settings_.theme());
    applyMenuBarTheme();
    applyTitleBarColors(hwnd_, renderer_.theme());
    renderer_.invalidateBackground();            // force the glass background to be re-rendered
    renderer_.ensureBackground(hwnd_);
    syncMenus();
    /* repaint the frame, the background AND every owner-drawn child right now */
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void MainWindow::applyRefresh(int ms)
{
    settings_.setRefreshMs(ms);
    samplingIntervalMs_.store(settings_.refreshMs(), std::memory_order_relaxed);
    SetTimer(hwnd_, TIMER_ID, static_cast<UINT>(settings_.refreshMs()), nullptr);
    syncMenus();
}

void MainWindow::createMenus()
{
    static const wchar_t* const themeLabels[NTHEMES] = {
        L"Blue (Classic)", L"Red (Crimson)", L"Green (Emerald)", L"Yellow (Amber/Gold)", L"Purple (Amethyst)",
        L"Brown (Mocha)", L"White (Light)", L"Black (Midnight)", L"Teal (Ocean)", L"Orange (Ember)", L"Pink (Rose)" };
    static const wchar_t* const refreshLabels[] = {
        L"100 ms", L"250 ms", L"500 ms", L"1000 ms (1 sec)", L"2000 ms (2 sec)" };

    menuBar_ = CreateMenu();
    HMENU file = CreatePopupMenu(), tools = CreatePopupMenu();
    optionsMenu_ = CreatePopupMenu();
    themeMenu_ = CreatePopupMenu();
    refreshMenu_ = CreatePopupMenu();

    AppendMenuW(file, MF_STRING, cmd::Exit, L"Exit");

    for (int i = 0; i < NTHEMES; ++i) AppendMenuW(themeMenu_, MF_STRING, cmd::ThemeBase + i, themeLabels[i]);
    AppendMenuW(optionsMenu_, MF_POPUP, reinterpret_cast<UINT_PTR>(themeMenu_), L"Theme");
    AppendMenuW(optionsMenu_, MF_STRING, cmd::TopMost, L"Always on top");
    AppendMenuW(optionsMenu_, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(optionsMenu_, MF_STRING, cmd::About, L"About Core Temp");

    for (size_t i = 0; i < kRefreshChoices.size(); ++i)
        AppendMenuW(refreshMenu_, MF_STRING, cmd::FreqBase + static_cast<int>(i), refreshLabels[i]);
    AppendMenuW(tools, MF_POPUP, reinterpret_cast<UINT_PTR>(refreshMenu_), L"Refresh Frequency");
    AppendMenuW(tools, MF_STRING, cmd::Reset, L"Reset Min/Max Readings");
    AppendMenuW(tools, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tools, MF_STRING, cmd::Open3DView, L"Open 3D Gaming PC Viewer");
    AppendMenuW(tools, MF_STRING, cmd::LogStart, L"Start CSV Telemetry Logging");
    AppendMenuW(tools, MF_STRING, cmd::LogStop, L"Stop CSV Telemetry Logging");

    /* owner-drawn top level items so the menu bar follows the theme */
    auto addTop = [this](UINT pos, HMENU sub, const wchar_t* text) {
        MENUITEMINFOW mi{};
        mi.cbSize = sizeof mi;
        mi.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_DATA;
        mi.fType = MFT_OWNERDRAW;
        mi.hSubMenu = sub;
        mi.dwItemData = reinterpret_cast<ULONG_PTR>(text);   // string literals: static lifetime
        InsertMenuItemW(menuBar_, pos, TRUE, &mi);
    };
    addTop(0, file, L"File");
    addTop(1, optionsMenu_, L"Options");
    addTop(2, tools, L"Tools");
}

bool MainWindow::onMeasureMenuItem(MEASUREITEMSTRUCT* mi)
{
    if (!mi || mi->CtlType != ODT_MENU || !mi->itemData) return false;
    const wchar_t* text = reinterpret_cast<const wchar_t*>(mi->itemData);
    HDC dc = GetDC(hwnd_);
    SIZE sz = { 0, 0 };
    HFONT old = static_cast<HFONT>(SelectObject(dc, font_.get()));
    GetTextExtentPoint32W(dc, text, static_cast<int>(wcslen(text)), &sz);
    SelectObject(dc, old);
    ReleaseDC(hwnd_, dc);
    mi->itemWidth = static_cast<UINT>(sz.cx + 28);
    mi->itemHeight = 26;
    return true;
}

bool MainWindow::onDrawMenuItem(const DRAWITEMSTRUCT* di)
{
    if (!di || di->CtlType != ODT_MENU || !di->itemData) return false;
    const Theme& T = renderer_.theme();
    const wchar_t* text = reinterpret_cast<const wchar_t*>(di->itemData);
    COLORREF bg = T.cap;
    if (di->itemState & ODS_SELECTED)
        bg = RGB(std::min(GetRValue(T.cap) + 24, 255), std::min(GetGValue(T.cap) + 24, 255), std::min(GetBValue(T.cap) + 24, 255));
    HBRUSH br = CreateSolidBrush(bg);
    FillRect(di->hDC, &di->rcItem, br);
    DeleteObject(br);
    SetBkMode(di->hDC, TRANSPARENT);
    SetTextColor(di->hDC, T.capText);
    RECT tr = di->rcItem;
    tr.left += 12; tr.right -= 8;
    DrawTextW(di->hDC, text, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_LEFT);
    if (di->itemState & ODS_FOCUS) DrawFocusRect(di->hDC, &di->rcItem);
    return true;
}

}  // namespace ct
