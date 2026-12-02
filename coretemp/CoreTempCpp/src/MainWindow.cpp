#include "MainWindow.h"

#include "CpuMonitor.h"
#include "GpuMonitor.h"
#include "PowerPlan.h"
#include "ProcessManager.h"
#include "QtBridge.h"
#include "StorageMonitor.h"
#include "StringUtil.h"
#include "SystemMonitor.h"
#include "Theme.h"

#include <algorithm>
#include <shellapi.h>

namespace coretemp {

MainWindow::MainWindow(HINSTANCE inst)
    : inst_(inst), hwnd_(nullptr), exeDir_(executableDirectory()), settings_(exeDir_), monitors_(true), cleaner_()
#ifndef CORETEMP_WITH_QT
      , guard_(static_cast<double>(settings_.alertCelsius())), logger_()
#endif
{
}

// Vereiste 42: 42. dynamic memory removing (delete or kill children)
// bus_ is met new aangemaakt (zie initBackends). Het verwijderen van de SensorBus verwijdert ook al
// zijn Qt-kinderen (CSV-logger en alarmrelay): het ouder/kind-eigendom van Qt 'doodt de kinderen'.
MainWindow::~MainWindow()
{
#ifdef CORETEMP_WITH_QT
    delete bus_;
#endif
}

void MainWindow::initBackends()
{
    settings_.load();
    renderer_.setTheme(settings_.theme());

    monitors_.initAll(exeDir_);                         // CPU, GPU, storage, system: all through Monitor::init
    monitors_.setIntervalAll(settings_.refreshMs());
    displays_ = enumerateDisplays();
#ifndef CORETEMP_WITH_QT
    guard_.setThreshold(static_cast<double>(settings_.alertCelsius()));   // settings are loaded now
#endif

    /* re-apply the saved power plan on start-up */
    power::apply(settings_.powerPlan());

#ifdef CORETEMP_WITH_QT
    // Vereiste 41: 41. dynamic memory allocation (new)
    // De Qt-objecten worden met new aangemaakt en vormen een boom: bus_ is de ouder van de logger
    // en van de relay, zodat ze samen met bus_ worden verwijderd (zie ~MainWindow).
    bus_ = new SensorBus(static_cast<double>(settings_.alertCelsius()));
    qtLogger_ = new CsvLoggerQt(bus_);
    auto* relay = new AlertRelay([this](double c) { showAlert(c); }, [this]() { clearAlert(); }, bus_);
    // Vereiste 52: 52. useful usage of signals/slots
    // De bus weet niet wie in een meting geïnteresseerd is: hij zendt enkel signalen uit. De logger
    // en het alarmrelay verbinden hun slots, zodat loggen en alarmeren losgekoppeld zijn van de
    // meetcode en van elkaar. Extra luisteraars toevoegen vraagt geen wijziging in de meetcode.
    QObject::connect(bus_, &SensorBus::snapshotReady, qtLogger_, &CsvLoggerQt::onSnapshot, Qt::DirectConnection);
    QObject::connect(bus_, &SensorBus::thermalAlert, relay, &AlertRelay::onAlert, Qt::DirectConnection);
    QObject::connect(bus_, &SensorBus::thermalRecovered, relay, &AlertRelay::onRecovered, Qt::DirectConnection);
#endif
}

SensorSnapshot MainWindow::buildSnapshot() const
{
    SensorSnapshot snap;
    const auto& temps = monitors_.cpu().temps();
    if (!temps.empty()) snap.cpuTemp = temps.front();        // copy constructor / assignment of a reading
    const GpuStats& gpu = monitors_.gpu().stats();
    if (gpu.tempOk) snap.gpuTemp.update(gpu.temp);
    snap.cpuLoadPercent = monitors_.cpu().totalLoad();
    snap.cpuPowerWatt = monitors_.cpu().packagePower();
    snap.gpuLoadPercent = gpu.loadOk ? gpu.load : 0.0;
    const SystemStats& sys = monitors_.system().stats();
    snap.ramPercent = sys.ramTotal > 0 ? 100.0 * (sys.ramTotal - sys.ramAvail) / sys.ramTotal : 0.0;
    return snap;
}

CsvLogger& MainWindow::csvLogger()
{
#ifdef CORETEMP_WITH_QT
    return qtLogger_->logger();
#else
    return logger_;
#endif
}

void MainWindow::publishSnapshot()
{
    const SensorSnapshot snap = buildSnapshot();
#ifdef CORETEMP_WITH_QT
    bus_->publish(snap);        // the signals deliver it to the logger and the alert relay
#else
    logger_.onSnapshot(snap);
    double hottest = 0.0;
    if (snap.hottest(hottest)) {
        const ThermalGuard::Event e = guard_.update(hottest);
        if (e == ThermalGuard::Event::Raised) showAlert(guard_.average());
        else if (e == ThermalGuard::Event::Cleared) clearAlert();
    }
#endif
}

void MainWindow::toggleLogging()
{
    CsvLogger& log = csvLogger();
    if (log.active()) {
        log.stop();
    } else {
        // Vereiste 48: 48. useful exception handling
        // Het logbestand openen kan mislukken (map alleen-lezen, schijf vol). CsvLogger::start
        // gooit dan een std::runtime_error en de gebruiker krijgt een duidelijke melding in plaats
        // van stilzwijgend ontbrekende data.
        try {
            log.start(exeDir_ + L"coretemp_log.csv");
        } catch (const std::exception& e) {
            const std::wstring text = L"Cannot start logging: " + str::widen(e.what());
            MessageBoxW(hwnd_, text.c_str(), L"CSV logging", MB_OK | MB_ICONWARNING);
        }
    }
    if (toolsMenu_ != nullptr)
        CheckMenuItem(toolsMenu_, Cmd::ToggleLog, MF_BYCOMMAND | (log.active() ? MF_CHECKED : MF_UNCHECKED));
}

void MainWindow::showAlert(double celsius)
{
    const std::wstring title = str::format(L"Core Temp - HIGH TEMPERATURE %.0f\u00B0C", celsius);
    SetWindowTextW(hwnd_, title.c_str());
    FLASHWINFO fi{};
    fi.cbSize = sizeof fi;
    fi.hwnd = hwnd_;
    fi.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;   // flash the taskbar button until the window is focused
    fi.uCount = 5;
    FlashWindowEx(&fi);
}

void MainWindow::clearAlert()
{
    SetWindowTextW(hwnd_, L"Core Temp");
}

void MainWindow::openShellTarget(const wchar_t* target, const wchar_t* args)
{
    HINSTANCE r = ShellExecuteW(nullptr, L"open", target, args, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(r) <= 32)
        MessageBoxW(nullptr, L"Windows could not open this tool.", L"Core Temp", MB_OK | MB_ICONINFORMATION);
}

void MainWindow::switchPage(Page p)
{
    renderer_.setPage(p);
    renderer_.invalidateBackground();
    for (HWND child = GetWindow(hwnd_, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        const ControlMeta meta = ControlMeta::unpack(GetWindowLongPtrW(child, GWLP_USERDATA));
        const int id = GetDlgCtrlID(child);
        const bool isTab = id >= Cmd::TabDash && id <= Cmd::TabProc;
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
        CheckMenuRadioItem(themeMenu_, Cmd::ThemeBase, Cmd::ThemeBase + Config::kThemeCount - 1,
                           Cmd::ThemeBase + settings_.theme(), MF_BYCOMMAND);
    if (refreshMenu_) {
        for (size_t i = 0; i < Config::kRefreshChoices.size(); ++i) {
            if (Config::kRefreshChoices[i] == settings_.refreshMs()) {
                CheckMenuRadioItem(refreshMenu_, Cmd::FreqBase, Cmd::FreqBase + static_cast<int>(Config::kRefreshChoices.size()) - 1,
                                   Cmd::FreqBase + static_cast<int>(i), MF_BYCOMMAND);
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
    monitors_.setIntervalAll(settings_.refreshMs());
    SetTimer(hwnd_, Config::kTimerId, static_cast<UINT>(settings_.refreshMs()), nullptr);
    syncMenus();
}

void MainWindow::createMenus()
{
    static const wchar_t* const themeLabels[Config::kThemeCount] = {
        L"Blue (Classic)", L"Red (Crimson)", L"Green (Emerald)", L"Yellow (Amber/Gold)", L"Purple (Amethyst)",
        L"Brown (Mocha)", L"White (Light)", L"Black (Midnight)", L"Teal (Ocean)", L"Orange (Ember)", L"Pink (Rose)" };
    static const wchar_t* const refreshLabels[] = {
        L"1 ms (Maximum)", L"50 ms", L"100 ms", L"250 ms", L"500 ms", L"1000 ms (1 sec)", L"2000 ms (2 sec)" };

    menuBar_ = CreateMenu();
    HMENU file = CreatePopupMenu();
    HMENU tools = CreatePopupMenu();
    toolsMenu_ = tools;
    optionsMenu_ = CreatePopupMenu();
    themeMenu_ = CreatePopupMenu();
    refreshMenu_ = CreatePopupMenu();

    AppendMenuW(file, MF_STRING, Cmd::Exit, L"Exit");

    for (int i = 0; i < Config::kThemeCount; ++i) AppendMenuW(themeMenu_, MF_STRING, Cmd::ThemeBase + i, themeLabels[i]);
    AppendMenuW(optionsMenu_, MF_POPUP, reinterpret_cast<UINT_PTR>(themeMenu_), L"Theme");
    AppendMenuW(optionsMenu_, MF_STRING, Cmd::TopMost, L"Always on top");
    AppendMenuW(optionsMenu_, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(optionsMenu_, MF_STRING, Cmd::About, L"About Core Temp");

    for (size_t i = 0; i < Config::kRefreshChoices.size(); ++i)
        AppendMenuW(refreshMenu_, MF_STRING, Cmd::FreqBase + static_cast<int>(i), refreshLabels[i]);
    AppendMenuW(tools, MF_POPUP, reinterpret_cast<UINT_PTR>(refreshMenu_), L"Refresh Frequency");
    AppendMenuW(tools, MF_STRING, Cmd::Reset, L"Reset Min/Max Readings");
    AppendMenuW(tools, MF_STRING, Cmd::ToggleLog, L"CSV logging (coretemp_log.csv)");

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

LRESULT MainWindow::onCreate()
{
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    font_.reset(CreateFontIndirectW(&ncm.lfMessageFont));
    renderer_.setFont(static_cast<HFONT>(font_.get()));
    applyMenuBarTheme();
    applyTitleBarColors(hwnd_, renderer_.theme());

    /* top navigation bar */
    columnOffset_ = 0;
    makeControl(L"BUTTON", L"1. Dashboard",       BS_PUSHBUTTON, 10, 8, 240, 26, Kind::TabButton, Page::All, Cmd::TabDash);
    makeControl(L"BUTTON", L"2. System Cleaner",  BS_PUSHBUTTON, 260, 8, 240, 26, Kind::TabButton, Page::All, Cmd::TabClean);
    makeControl(L"BUTTON", L"3. System Optimizer", BS_PUSHBUTTON, 510, 8, 240, 26, Kind::TabButton, Page::All, Cmd::TabOpt);
    makeControl(L"BUTTON", L"4. Process Manager", BS_PUSHBUTTON, 760, 8, 240, 26, Kind::TabButton, Page::All, Cmd::TabProc);

    const int h1 = buildCpuColumn();
    const int h2 = buildGpuColumn();
    const int h3 = buildStorageColumn();
    buildCleanerPage();
    buildOptimizerPage();
    buildProcessPage();

    cleanerUi_.status.set(L"Ready");
    optimizerUi_.ramStatus.set(L"Idle");
    optimizerUi_.dnsStatus.set(L"Ready");
    optimizerUi_.powerStatus.set(settings_.powerPlan() == 1 ? L"High Performance" : L"Balanced");

    columnOffset_ = 0;
    RECT rc = { 0, 0, Config::kColumnWidth * 3 - 2, std::max({ h1, h2, h3 }) };
    AdjustWindowRectEx(&rc, static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE)), TRUE, 0);
    SetWindowPos(hwnd_, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER);

    SetWindowTextW(gpuUi_.note, monitors_.gpu().stats().note.c_str());

    switchPage(Page::Dash);
    tick();
    SetTimer(hwnd_, Config::kTimerId, static_cast<UINT>(settings_.refreshMs()), nullptr);
    return 0;
}

void MainWindow::onCommand(int id)
{
    if (id >= Cmd::ThemeBase && id < Cmd::ThemeBase + Config::kThemeCount) { applyTheme(id - Cmd::ThemeBase); return; }
    if (id >= Cmd::FreqBase && id < Cmd::FreqBase + static_cast<int>(Config::kRefreshChoices.size())) {
        applyRefresh(Config::kRefreshChoices[static_cast<size_t>(id - Cmd::FreqBase)]);
        return;
    }

    switch (id) {
    case Cmd::Exit: DestroyWindow(hwnd_); break;

    case Cmd::Reset:
        monitors_.resetAll();       // every monitor resets itself (virtual resetMinMax)
        break;
    case Cmd::TopMost: {
        const bool on = !settings_.alwaysOnTop();
        settings_.setAlwaysOnTop(on);
        CheckMenuItem(optionsMenu_, Cmd::TopMost, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
        SetWindowPos(hwnd_, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        break;
    }
    case Cmd::About:
        MessageBoxW(hwnd_, L"Core Temp (Custom Glass Edition, C++)\nMulti-theme system dashboard, performance optimizer and monitor analyzer.",
                    L"About", MB_OK | MB_ICONINFORMATION);
        break;

    case Cmd::ToggleLog: toggleLogging(); break;

    case Cmd::TabDash:  switchPage(Page::Dash); break;
    case Cmd::TabClean: switchPage(Page::Clean); break;
    case Cmd::TabOpt:   switchPage(Page::Opt); break;
    case Cmd::TabProc:  switchPage(Page::Proc); updateProcesses(); break;

    case Cmd::ScanJunk:
        if (cleaner_.startScan()) cleanerUi_.status.set(L"Scanning...");   // runs on a worker thread
        else cleanerUi_.status.set(L"Busy, please wait...");
        break;
    case Cmd::CleanJunk:
        if (MessageBoxW(hwnd_, L"This will remove files from your user Temp folder, Windows Temp, Prefetch and the Recycle Bin. Continue?",
                        L"Confirm cleanup", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
            if (cleaner_.startClean()) cleanerUi_.status.set(L"Cleaning Junk...");
            else cleanerUi_.status.set(L"Busy, please wait...");
        }
        break;
    case Cmd::OpenTemp: {
        wchar_t temp[MAX_PATH];
        if (GetTempPathW(MAX_PATH, temp)) openShellTarget(temp, nullptr);
        break;
    }
    case Cmd::OpenRecycle: openShellTarget(L"explorer.exe", L"shell:RecycleBinFolder"); break;
    case Cmd::OpenTaskMgr: openShellTarget(L"taskmgr.exe", nullptr); break;
    case Cmd::OpenResMon:  openShellTarget(L"resmon.exe", nullptr); break;
    case Cmd::OpenStartup: openShellTarget(L"ms-settings:startupapps", nullptr); break;
    case Cmd::OpenPower:   openShellTarget(L"powercfg.cpl", nullptr); break;

    case Cmd::TrimRam:
        optimizerUi_.ramStatus.setf(L"Trimmed %lu Procs", SystemCleaner::trimWorkingSets());
        break;
    case Cmd::FlushDns:
        optimizerUi_.dnsStatus.set(SystemCleaner::flushDns() ? L"Flushed OK" : L"Done");
        break;
    case Cmd::PwrHigh:
        settings_.setPowerPlan(1);
        power::apply(1);
        optimizerUi_.powerStatus.set(L"High Performance");
        break;
    case Cmd::PwrBalanced:
        settings_.setPowerPlan(0);
        power::apply(0);
        optimizerUi_.powerStatus.set(L"Balanced");
        break;

    case Cmd::ProcRefresh: updateProcesses(); break;
    case Cmd::ProcKill:
        if (processUi_.pids[0] > 4) {
            const std::wstring prompt = str::format(L"End the top memory-using process? (PID %lu)\nSave any work in that application first.",
                                                    processUi_.pids[0]);
            if (MessageBoxW(hwnd_, prompt.c_str(), L"Confirm process termination", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
                ProcessManager::terminate(processUi_.pids[0]);
                updateProcesses();
            }
        }
        break;
    case Cmd::ProcBoost:
        if (processUi_.pids[0] > 4) {
            ProcessManager::boost(processUi_.pids[0]);
            updateProcesses();
        }
        break;
    default: break;
    }
}

LRESULT MainWindow::handle(HWND h, UINT m, WPARAM w, LPARAM l)
{
    hwnd_ = h;
    switch (m) {
    case WM_CREATE:
        return onCreate();
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        renderer_.ensureBackground(h);
        renderer_.paintBackground(dc, ps.rcPaint);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MEASUREITEM:
        if (onMeasureMenuItem(reinterpret_cast<MEASUREITEMSTRUCT*>(l))) return TRUE;
        break;
    case WM_DRAWITEM: {
        const auto* di = reinterpret_cast<const DRAWITEMSTRUCT*>(l);
        if (onDrawMenuItem(di)) return TRUE;
        if (di && (di->CtlType == ODT_STATIC || di->CtlType == ODT_BUTTON)) { renderer_.drawCell(*di); return TRUE; }
        break;
    }
    case WM_TIMER:
        tick();
        return 0;
    case WM_COMMAND:
        onCommand(static_cast<int>(LOWORD(w)));
        return 0;
    case WM_DESTROY:
        KillTimer(h, Config::kTimerId);
        settings_.save();
        renderer_.invalidateBackground();   // release the DIB before the font goes away
        menuBrush_.reset();
        font_.reset();
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK MainWindow::wndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    MainWindow* self;
    if (m == WM_NCCREATE) {
        self = static_cast<MainWindow*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    }
    return self ? self->handle(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

/* sub-class of the (disabled) combo boxes so they are drawn in the glass style */

LRESULT CALLBACK MainWindow::comboProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(GetParent(h), GWLP_USERDATA));
    if (self && m == WM_ERASEBKGND) return 1;
    if (self && m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        self->renderer_.paintCombo(h, dc, rc.right, rc.bottom);
        EndPaint(h, &ps);
        return 0;
    }
    return CallWindowProcW(comboOldProc_, h, m, w, l);
}

int MainWindow::run(int showCmd)
{
    initBackends();

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof wc;
    wc.lpfnWndProc   = &MainWindow::wndProc;
    wc.hInstance     = inst_;
    wc.hCursor       = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_BTNFACE + 1));
    wc.lpszClassName = L"CoreTempCpp";
    RegisterClassExW(&wc);

    createMenus();

    HWND h = CreateWindowExW(0, L"CoreTempCpp", L"Core Temp",
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1040, 740, nullptr, menuBar_, inst_,
                             this);   // "this" travels as lpCreateParams: wndProc needs it to find our object
    if (!h) return 1;

    if (settings_.alwaysOnTop()) {
        CheckMenuItem(optionsMenu_, Cmd::TopMost, MF_BYCOMMAND | MF_CHECKED);
        SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    }
    syncMenus();
    ShowWindow(h, showCmd);
    UpdateWindow(h);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

}  // namespace coretemp
