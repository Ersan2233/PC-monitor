// MainWindow.h - the main window: owns every monitor and the whole user interface
#ifndef CORETEMP_MAINWINDOW_H
#define CORETEMP_MAINWINDOW_H

#include "Config.h"
#include "CsvLogger.h"
#include "GlassRenderer.h"
#include "MonitorHub.h"
#include "Platform.h"
#include "SensorSnapshot.h"
#include "Settings.h"
#include "SystemCleaner.h"
#include "ThermalGuard.h"
#include "UiModel.h"
#include "WinUtil.h"

#include <memory>
#include <string>
#include <vector>

namespace coretemp {

#ifdef CORETEMP_WITH_QT
class SensorBus;
class CsvLoggerQt;
#endif

// Vereiste 56: 56. meaningful usage of a GUI (not just a screen that shows some text and a textfield)
// Het programma is een echte desktoptoepassing: vier pagina's (dashboard, systeemcleaner,
// optimizer, procesbeheer) met tabknoppen, een menubalk met 11 kleurthema's (bewaard), instelbare
// verversingssnelheid, altijd-bovenaan en CSV-logging, live waarden elke seconde met orbs en
// balken, knoppen die echt iets doen (junk opruimen, RAM/DNS leegmaken, energieprofiel wisselen,
// proces beëindigen) en een temperatuuralarm in de titelbalk. De look wordt getekend door onze
// eigen GlassRenderer.
class MainWindow {
public:
    explicit MainWindow(HINSTANCE inst);
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;
    ~MainWindow();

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
    void initBackends();
    void createMenus();
    static std::vector<MonitorInfo> enumerateDisplays();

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
    void updateCpu();
    void updateGpu();
    void updateMemory();
    void updateStorage();
    void updateProcesses();

    static void openShellTarget(const wchar_t* target, const wchar_t* args);

    /* ---- data ---- */
    HINSTANCE    inst_;
    HWND         hwnd_ = nullptr;
    std::wstring exeDir_;            // must be declared before settings_
    Settings     settings_;

    MonitorHub     monitors_;        // composition: owns CPU, GPU, storage and system monitor
    SystemCleaner  cleaner_;         // runs its scan / clean on a worker thread
    std::vector<MonitorInfo> displays_;   // attached display monitors (shown on the dashboard)

    /* temperature alarm + CSV logging */
    SensorSnapshot buildSnapshot() const;
    void publishSnapshot();
    void toggleLogging();
    void showAlert(double celsius);
    void clearAlert();
    CsvLogger& csvLogger();
#ifdef CORETEMP_WITH_QT
    SensorBus*   bus_ = nullptr;     // Qt object tree: owns its children (logger, ...)
    CsvLoggerQt* qtLogger_ = nullptr;
#else
    ThermalGuard guard_;
    CsvLogger    logger_;
#endif

    GlassRenderer renderer_;
    UniqueGdi font_;
    UniqueGdi menuBrush_;

    HMENU menuBar_ = nullptr, optionsMenu_ = nullptr, themeMenu_ = nullptr, refreshMenu_ = nullptr, toolsMenu_ = nullptr;

    int  columnOffset_ = 0;          // x offset of the column that is being built
    int  tick_ = 0;

    CpuUi       cpuUi_;
    GpuUi       gpuUi_;
    StorageUi   storageUi_;
    CleanerUi   cleanerUi_;
    OptimizerUi optimizerUi_;
    ProcessUi   processUi_;

    static inline WNDPROC comboOldProc_ = nullptr;
};

}  // namespace coretemp

#endif  // CORETEMP_MAINWINDOW_H
