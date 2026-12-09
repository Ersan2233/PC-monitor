// MainWindow_Window.cpp - MainWindow: window procedure, command handling and the message loop.

#include "core/Platform.h"
#include "ui/MainWindow.h"

namespace ct {

/* ======================================================================
 *  MainWindow: window procedure
 * ====================================================================== */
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
    makeControl(L"BUTTON", L"1. Dashboard",       BS_PUSHBUTTON, 10, 8, 240, 26, Kind::TabButton, Page::All, cmd::TabDash);
    makeControl(L"BUTTON", L"2. System Cleaner",  BS_PUSHBUTTON, 260, 8, 240, 26, Kind::TabButton, Page::All, cmd::TabClean);
    makeControl(L"BUTTON", L"3. System Optimizer", BS_PUSHBUTTON, 510, 8, 240, 26, Kind::TabButton, Page::All, cmd::TabOpt);
    makeControl(L"BUTTON", L"4. Process Manager", BS_PUSHBUTTON, 760, 8, 240, 26, Kind::TabButton, Page::All, cmd::TabProc);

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
    RECT rc = { 0, 0, COL_W * 3 - 2, std::max({ h1, h2, h3 }) };
    AdjustWindowRectEx(&rc, static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE)), TRUE, 0);
    SetWindowPos(hwnd_, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER);

    SetWindowTextW(gpuUi_.note, gpu_.stats().note.c_str());

    switchPage(Page::Dash);
    if (!startSamplingThread()) {
        MessageBoxW(hwnd_, L"The background sensor worker could not be started. The monitor will use synchronous sampling, which may make the interface less responsive.",
                    L"Core Temp - sampling warning", MB_OK | MB_ICONWARNING);
    }
    tick();
    SetTimer(hwnd_, TIMER_ID, static_cast<UINT>(settings_.refreshMs()), nullptr);
    return 0;
}

void MainWindow::onCommand(int id)
{
    if (id >= cmd::ThemeBase && id < cmd::ThemeBase + NTHEMES) { applyTheme(id - cmd::ThemeBase); return; }
    if (id >= cmd::FreqBase && id < cmd::FreqBase + static_cast<int>(kRefreshChoices.size())) {
        applyRefresh(kRefreshChoices[static_cast<size_t>(id - cmd::FreqBase)]);
        return;
    }

    switch (id) {
    case cmd::Exit: DestroyWindow(hwnd_); break;

    case cmd::Reset:
        if (samplingThreadStarted_)
            resetRequested_.store(true, std::memory_order_release);
        else {
            cpu_.resetMinMax();
            gpu_.resetMinMax();
            system_.resetNetworkTotals();
        }
        break;
    case cmd::Open3DView: {
        const std::wstring viewerPath = exeDir_ + L"coretemp3d_viewer.exe";
        const DWORD attributes = GetFileAttributesW(viewerPath.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            const std::wstring message =
                L"The 3D viewer executable is missing:\n\n" + viewerPath +
                L"\n\nBuild the CMake target 'coretemp3d_viewer'. Both coretemp.exe and coretemp3d_viewer.exe must be in the same output folder.";
            MessageBoxW(hwnd_, message.c_str(), L"3D PC Viewer - executable not found", MB_OK | MB_ICONWARNING);
            break;
        }

        SHELLEXECUTEINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
        info.lpVerb = L"open";
        info.lpFile = viewerPath.c_str();
        info.lpDirectory = exeDir_.c_str();
        info.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&info)) {
            const DWORD error = GetLastError();
            wchar_t systemMessage[512]{};
            FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                           nullptr, error, 0, systemMessage, static_cast<DWORD>(std::size(systemMessage)), nullptr);
            const std::wstring message =
                L"Windows found the 3D viewer, but could not start it.\n\n"
                L"Windows error " + std::to_wstring(error) + L": " + systemMessage +
                L"\nCheck that the Qt 6 runtime DLLs and Qt Quick 3D QML plugins are deployed next to the viewer.\n"
                L"Run the CMake build with windeployqt enabled.";
            MessageBoxW(hwnd_, message.c_str(), L"3D PC Viewer - startup failed", MB_OK | MB_ICONERROR);
        }
        if (info.hProcess) CloseHandle(info.hProcess);
        break;
    }
    case cmd::LogStart: startTelemetryLogging(); break;
    case cmd::LogStop:  stopTelemetryLogging(); break;
    case cmd::TopMost: {
        const bool on = !settings_.alwaysOnTop();
        settings_.setAlwaysOnTop(on);
        CheckMenuItem(optionsMenu_, cmd::TopMost, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
        SetWindowPos(hwnd_, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        break;
    }
    case cmd::About:
        MessageBoxW(hwnd_, L"Core Temp (Custom Glass Edition, C++)\nMulti-theme system dashboard, performance optimizer and monitor analyzer.",
                    L"About", MB_OK | MB_ICONINFORMATION);
        break;

    case cmd::TabDash:  switchPage(Page::Dash); break;
    case cmd::TabClean: switchPage(Page::Clean); break;
    case cmd::TabOpt:   switchPage(Page::Opt); break;
    case cmd::TabProc:  switchPage(Page::Proc); updateProcesses(); break;

    case cmd::ScanJunk:
        cleanerUi_.status.set(L"Scanning...");
        cleaner_.scan();
        cleanerUi_.status.set(L"Scan complete");
        updateStorage();
        break;
    case cmd::CleanJunk:
        if (MessageBoxW(hwnd_, L"This will remove files from your user Temp folder, Windows Temp, Prefetch and the Recycle Bin. Continue?",
                        L"Confirm cleanup", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
            cleanerUi_.status.set(L"Cleaning Junk...");
            cleaner_.clean();
            cleanerUi_.status.set(L"Cleanup complete");
            updateStorage();
        }
        break;
    case cmd::OpenTemp: {
        wchar_t temp[MAX_PATH];
        if (GetTempPathW(MAX_PATH, temp)) openShellTarget(temp, nullptr);
        break;
    }
    case cmd::OpenRecycle: openShellTarget(L"explorer.exe", L"shell:RecycleBinFolder"); break;
    case cmd::OpenTaskMgr: openShellTarget(L"taskmgr.exe", nullptr); break;
    case cmd::OpenResMon:  openShellTarget(L"resmon.exe", nullptr); break;
    case cmd::OpenStartup: openShellTarget(L"ms-settings:startupapps", nullptr); break;
    case cmd::OpenPower:   openShellTarget(L"powercfg.cpl", nullptr); break;

    case cmd::TrimRam:
        optimizerUi_.ramStatus.setf(L"Trimmed %lu Procs", SystemCleaner::trimWorkingSets());
        break;
    case cmd::FlushDns:
        optimizerUi_.dnsStatus.set(SystemCleaner::flushDns() ? L"Flushed OK" : L"Done");
        break;
    case cmd::PwrHigh:
        settings_.setPowerPlan(1);
        power::apply(1);
        optimizerUi_.powerStatus.set(L"High Performance");
        break;
    case cmd::PwrBalanced:
        settings_.setPowerPlan(0);
        power::apply(0);
        optimizerUi_.powerStatus.set(L"Balanced");
        break;

    case cmd::ProcRefresh: updateProcesses(); break;
    case cmd::ProcKill:
        if (processUi_.pids[0] > 4) {
            const std::wstring prompt = str::format(L"End the top memory-using process? (PID %lu)\nSave any work in that application first.",
                                                    processUi_.pids[0]);
            if (MessageBoxW(hwnd_, prompt.c_str(), L"Confirm process termination", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
                ProcessManager::terminate(processUi_.pids[0]);
                updateProcesses();
            }
        }
        break;
    case cmd::ProcBoost:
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
        if (w == TIMER_ID) tick();
        return 0;
    case WM_APP_SAMPLES_READY:
        if (!shuttingDown_) onSamplesReady();
        return 0;
    case WM_COMMAND:
        onCommand(static_cast<int>(LOWORD(w)));
        return 0;
    case WM_DESTROY:
        shuttingDown_ = true;
        KillTimer(h, TIMER_ID);
        stopSamplingThread();
        if (telemetryLogger_) {
            telemetryLogger_->stop();
            telemetryLogger_.reset();
        }
        telemetryPublisher_.close();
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
    telemetryPublisher_.open();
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
                             CW_USEDEFAULT, CW_USEDEFAULT, 1040, 740, nullptr, menuBar_, inst_, this);
    if (!h) return 1;

    if (settings_.alwaysOnTop()) {
        CheckMenuItem(optionsMenu_, cmd::TopMost, MF_BYCOMMAND | MF_CHECKED);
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

}  // namespace ct
