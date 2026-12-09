#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// MainWindow.h - MainWindow: owns every monitor object and the whole dashboard UI.

#include "core/Platform.h"
#include "core/Constants.h"
#include "core/Settings.h"
#include "core/PowerPlan.h"
#include "core/Win32Handles.h"
#include "hardware/board/SmbiosInfo.h"
#include "hardware/cpu/CpuMonitor.h"
#include "hardware/gpu/GpuMonitor.h"
#include "hardware/storage/StorageMonitor.h"
#include "system/SystemMonitor.h"
#include "system/SystemCleaner.h"
#include "system/ProcessManager.h"
#include "ui/GlassRenderer.h"
#include "ui/UiModel.h"
#include "PcTelemetryShared.h"
#include "TelemetryLogging.h"

namespace ct {

/* ======================================================================
 *  MainWindow: owns every monitor object and the whole UI
 * ====================================================================== */
// Vereiste 56: meaningful usage of a GUI (not just a screen that shows some text and a textfield)
// MainWindow owns a multi-page dashboard with live sensors, storage, cleaner,
// optimizer and process-management controls.
// Vereiste 30: default values in function definition
// MainWindow's helper declarations use default parameters for optional control IDs.
class MainWindow {
public:
    explicit MainWindow(HINSTANCE inst);
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    int run(int showCmd);

private:
    /* ---- window plumbing ---- */
    static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l);
    static LRESULT CALLBACK comboProc(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT handle(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT onCreate();
    void    onCommand(int id);
    bool    onMeasureMenuItem(MEASUREITEMSTRUCT* mi);
    bool    onDrawMenuItem(const DRAWITEMSTRUCT* di);

    /* ---- start-up ---- */
    static std::wstring executableDirectory();
    void initBackends();
    void createMenus();
    static std::vector<MonitorInfo> enumerateMonitors();

    /* ---- layout helpers ---- */
    HWND makeControl(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                     Kind kind, Page page, int id = 0);
    HWND makeText(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, Page page);
    void label(const std::wstring& text, int x, int y, int w, bool center, Page page);
    void value(Field& f, int x, int y, int w, bool center, Page page, Kind kind = Kind::Value);
    int  group(const std::wstring& title, int y, int rows, int extra, Page page);
    void row1(const wchar_t* lb, Field& f, int y, Page page);
    void row2(const wchar_t* l1, Field& f1, const wchar_t* l2, Field& f2, int y, Page page);
    void row3(const std::wstring& lb, Field& f, Field& load, int y, Page page, Kind loadKind = Kind::Orb);
    void button(const wchar_t* text, int x, int y, int w, int h, Page page, int id);

    int  buildTempTable(int y, size_t rows, const wchar_t* prefix, TempTable& t, int extra);
    int  buildCpuColumn();
    int  buildGpuColumn();
    int  buildStorageColumn();
    void buildCleanerPage();
    void buildOptimizerPage();
    void buildProcessPage();

    /* ---- pages, themes, refresh rate ---- */
    void switchPage(Page p);
    void applyTheme(int t);
    void applyRefresh(int ms);
    void applyMenuBarTheme();
    void syncMenus();

    /* ---- periodic work ---- */
    void tick();
    // Sensor polling is performed by a dedicated worker. These declarations
    // must stay in MainWindow because their definitions are below the class.
    bool startSamplingThread();
    void stopSamplingThread() noexcept;
    void samplingLoop() noexcept;
    void onSamplesReady();
    void sampleSynchronously();
    void updateCpu();
    void updateGpu();
    void updateMemory();
    void updateStorage();
    void updateProcesses();
    void publishTelemetry();
    void startTelemetryLogging();
    void stopTelemetryLogging();

    static void openShellTarget(const wchar_t* target, const wchar_t* args);

    /* ---- data ---- */
    HINSTANCE    inst_;
    HWND         hwnd_ = nullptr;
    HWND         sampleTargetHwnd_ = nullptr; // immutable HWND copy used by the worker thread
    std::wstring exeDir_;            // must be declared before settings_
    Settings     settings_;

    CpuMonitor     cpu_;
    SmbiosInfo     smbios_;
    GpuMonitor     gpu_;
    StorageMonitor storage_;
    SystemMonitor  system_;
    SystemCleaner  cleaner_;
    std::vector<MonitorInfo> monitors_;

    GlassRenderer renderer_;
    UniqueGdi font_;
    UniqueGdi menuBrush_;

    HMENU menuBar_ = nullptr, optionsMenu_ = nullptr, themeMenu_ = nullptr, refreshMenu_ = nullptr;

    int  columnOffset_ = 0;          // x offset of the column that is being built
    int  tick_ = 0;

    // Sensor collection runs away from the Win32 message loop. A two-event
    // handshake keeps monitor objects stable while the UI reads their results.
    HANDLE sampleRequestEvent_ = nullptr;
    HANDLE sampleCompleteEvent_ = nullptr;
    HANDLE sampleStopEvent_ = nullptr;
    std::thread sampleThread_;
    std::atomic<bool> samplePending_{false};
    std::atomic<bool> resetRequested_{false};
    std::atomic<int> samplingIntervalMs_{500};
    bool samplingThreadStarted_ = false;
    bool shuttingDown_ = false; // UI-thread flag; ignores queued worker messages during close.

    CpuUi       cpuUi_;
    GpuUi       gpuUi_;
    StorageUi   storageUi_;
    CleanerUi   cleanerUi_;
    OptimizerUi optimizerUi_;
    ProcessUi   processUi_;

    // Live data hand-off to the Qt Quick 3D companion viewer.
    telemetry::Publisher telemetryPublisher_;
    telemetry::RingBuffer telemetryHistory_;
    // Vereiste 50: useful usage of threads
    // MainWindow samples hardware on sampleThread_ so driver calls do not block the GUI.
    // CsvLogger uses a second worker thread; the UI timer only enqueues light snapshots.
    // Events and atomics coordinate the sampler; a mutex/condition_variable protects the logger queue.
    std::unique_ptr<telemetry::CsvLogger> telemetryLogger_;

    static inline WNDPROC comboOldProc_ = nullptr;
};

}  // namespace ct
