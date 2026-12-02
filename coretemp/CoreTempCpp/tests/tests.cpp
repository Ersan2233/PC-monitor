// tests.cpp - unit tests that need the Windows API (full test program)
//
// Vereiste 53: 53. test-driven development (= written test plan or unit tests)
// Het geschreven testplan is docs/TESTPLAN.md (testgevallen T01..T13 met verwacht resultaat); de
// unit tests automatiseren die gevallen. Nep-monitors en nep-registerlezers maken het mogelijk de
// logica te testen zonder echte hardware of administratorrechten. Start tests.exe (exitcode 0 =
// alles geslaagd).
#include "tests_common.h"

#include "ControlMeta.h"
#include "Config.h"
#include "CsvLogger.h"
#include "GpuBackend.h"
#include "HardwareAccess.h"
#include "Monitor.h"
#include "MonitorHub.h"
#include "ProcessManager.h"
#include "Settings.h"
#include "StringUtil.h"
#include "SystemCleaner.h"
#include "TemperatureSource.h"
#include "Theme.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <type_traits>

namespace coretemp {

/* friend of Settings: lets the tests look at the private INI path */
class SettingsTestAccess {
public:
    static const std::wstring& iniPath(Settings& s) { return s.path(); }
};

namespace tests {

/* ---- fakes ---- */
class FakeMonitor final : public Monitor {
public:
    FakeMonitor(std::wstring name, int* samples, int* resets)
        : Monitor(std::move(name)), samples_(samples), resets_(resets) {}
    void init(const std::wstring&) override { initialised = true; }
    void sample() override { ++*samples_; }
    void resetMinMax() override { ++*resets_; }
    bool initialised = false;
private:
    int* samples_;
    int* resets_;
};

class FakeCounterMonitor final : public Monitor {   // a second, different type
public:
    FakeCounterMonitor() : Monitor(L"Counter") {}
    void init(const std::wstring&) override {}
    void sample() override { value += 10; }
    int value = 0;
};

class FakeRegisters final : public IMsrReader, public ISmnReader {
public:
    bool readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR) override
    {
        hi = 0;
        if (msr == 0x1A2) { lo = 100u << 16; return true; }                 // Tjmax = 100
        if (msr == 0x19C) { lo = 0x80000000u | (40u << 16); return true; }  // 40 degrees below Tjmax
        return false;
    }
    bool readSmn(DWORD address, DWORD& value) override
    {
        if (address != 0x00059800) return false;
        value = static_cast<DWORD>(480) << 21;                             // 480 * 0.125 = 60 degrees
        return true;
    }
};

/* ---- T01 string helpers ---- */
static void testStrings()
{
    std::cout << "T01 string helpers\n";
    std::wstring name = L"Ryzen";
    CHECK(str::format(L"%ls-%d", name, 7) == L"Ryzen-7");
    CHECK(str::format(L"plain") == L"plain");
    CHECK(str::formatBytes(1536.0) == L"2 KB");
    CHECK(str::formatRate(2.0 * 1048576.0) == L"2.0 MB/s");
    CHECK(str::containsNoCase(L"NVIDIA GeForce", L"geforce"));
    CHECK(!str::containsNoCase(L"abc", L""));
    CHECK(str::narrow(L"abc") == "abc");
    CHECK(str::widen("abc") == L"abc");
}

/* ---- T06 Settings ---- */
static void testSettings()
{
    std::cout << "T06 Settings\n";
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "coretemp_test_settings";
    fs::remove_all(dir); fs::create_directories(dir);
    const std::wstring wdir = dir.wstring() + L"\\";
    {
        Settings s(wdir);
        s.load();
        CHECK(s.theme() == 0); CHECK(s.refreshMs() == 1000);        // defaults
        s.setTheme(9).setRefreshMs(250).setPowerPlan(1).setAlwaysOnTop(true).setAlertCelsius(77);   // chaining
        CHECK(fs::exists(fs::path(SettingsTestAccess::iniPath(s))));
        Settings copy(s);                                           // copy constructor
        CHECK(copy.theme() == 9 && copy.alertCelsius() == 77);
    }
    {
        Settings again(wdir);                                       // a "restart": values come back
        again.load();
        CHECK(again.theme() == 9); CHECK(again.refreshMs() == 250);
        CHECK(again.powerPlan() == 1); CHECK(again.alwaysOnTop()); CHECK(again.alertCelsius() == 77);
        again.setTheme(99);                                         // invalid values are clamped
        CHECK(again.theme() == 0);
        again.setRefreshMs(100000);
        CHECK(again.refreshMs() == 2000);
        again.setAlertCelsius(5);
        CHECK(again.alertCelsius() == 40);
    }
    fs::remove_all(dir);
}

/* ---- T07 CsvLogger (file I/O + exception) ---- */
static void testCsvLogger()
{
    std::cout << "T07 CsvLogger\n";
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() / "coretemp_test_log.csv";
    fs::remove(file);
    CsvLogger logger;
    CHECK(!logger.active());
    SensorSnapshot snap;
    snap.cpuTemp.update(61.5);
    snap.cpuLoadPercent = 42.4; snap.ramPercent = 55.0;
    logger.onSnapshot(snap);                                        // not started: nothing written
    CHECK(!fs::exists(file));
    logger.start(file.wstring());
    CHECK(logger.active());
    logger.onSnapshot(snap);
    logger.stop();
    std::ifstream in(file);
    std::string header, row;
    std::getline(in, header); std::getline(in, row);
    CHECK(header.rfind("time,cpu_temp_c", 0) == 0);
    CHECK(row.find(",61.5,42,") != std::string::npos);
    bool thrown = false;
    try { logger.start(L"Z:\\this\\folder\\does\\not\\exist\\log.csv"); } catch (const std::runtime_error&) { thrown = true; }
    CHECK(thrown);
    fs::remove(file);
}

/* ---- T08 polymorphism through MonitorHub ---- */
static void testPolymorphism()
{
    std::cout << "T08 polymorphism / MonitorHub\n";
    static_assert(std::is_abstract<Monitor>::value, "Monitor must be abstract");
    static_assert(std::is_abstract<TemperatureSource>::value, "TemperatureSource must be abstract");
    static_assert(std::is_abstract<GpuBackend>::value, "GpuBackend must be abstract");
    static_assert(std::has_virtual_destructor<Monitor>::value, "Monitor needs a virtual destructor");

    int samples = 0, resets = 0;
    MonitorHub hub(false);
    CHECK(hub.count() == 0);
    hub.add(std::make_unique<FakeMonitor>(L"A", &samples, &resets));
    hub.add(std::make_unique<FakeCounterMonitor>());                 // a different derived type
    hub.add(std::make_unique<FakeMonitor>(L"B", &samples, &resets));
    CHECK(hub.count() == 3);
    hub.initAll(L"");
    hub.sampleAll(); hub.sampleAll();
    CHECK(samples == 4);                                             // 2 fakes x 2 rounds
    hub.resetAll();
    CHECK(resets == 2);                                              // FakeCounterMonitor uses the default no-op
    CHECK(hub.at(0).name() == L"A"); CHECK(hub.at(1).name() == L"Counter");
    CHECK(dynamic_cast<const FakeCounterMonitor*>(&hub.at(1))->value == 20);
}

/* ---- T09 abstraction: temperature sources with fake registers ---- */
static void testTemperatureSources()
{
    std::cout << "T09 temperature sources\n";
    auto regs = std::make_shared<FakeRegisters>();
    AmdTctlSource amd(regs, L"Fake");
    CHECK(amd.probe());
    std::vector<TemperatureReading> r(1);
    amd.read(r);
    CHECK(r[0].valid()); CHECK_NEAR(r[0].current(), 60.0);
    CHECK(amd.tjMax() == 95);

    IntelDtsSource intel(regs, { 0, 2 }, L"Fake");
    CHECK(intel.probe()); CHECK(intel.sensorCount() == 2); CHECK(intel.tjMax() == 100);
    std::vector<TemperatureReading> cores(2);
    intel.read(cores);
    CHECK_NEAR(cores[0].current(), 60.0); CHECK_NEAR(cores[1].current(), 60.0);   // 100 - 40

    TemperatureSource& base = amd;                                   // used through the base class
    CHECK(base.description().find(L"AMD") != std::wstring::npos);
}

/* ---- T10 exception handling ---- */
static void testExceptions()
{
    std::cout << "T10 exceptions\n";
    PawnIoModule module;
    bool thrown = false;
    try { module.open(L"Z:\\no\\such\\folder\\", L"nothing.bin"); }
    catch (const HardwareException& e) { thrown = std::string(e.what()).size() > 5; }
    CHECK(thrown);
    bool readThrown = false;
    try { readBinaryFile(L"Z:\\no\\such\\file.bin"); } catch (const std::runtime_error&) { readThrown = true; }
    CHECK(readThrown);
}

/* ---- T11 ControlMeta + themes ---- */
static void testGuiData()
{
    std::cout << "T11 ControlMeta / themes\n";
    ControlMeta m;
    m.kind = Kind::BarGreen; m.center = true; m.vcenter = false; m.page = Page::Proc;
    const ControlMeta back = ControlMeta::unpack(m.pack());
    CHECK(back.kind == Kind::BarGreen); CHECK(back.center); CHECK(!back.vcenter); CHECK(back.page == Page::Proc);
    CHECK(static_cast<int>(Theme::all().size()) == Config::kThemeCount);
    CHECK(sizeof(Kind) == 1);
}

/* ---- T12 SystemCleaner: folder scan, delete and thread ---- */
static void testCleaner()
{
    std::cout << "T12 SystemCleaner\n";
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "coretemp_test_cleaner";
    fs::remove_all(dir); fs::create_directories(dir / "sub");
    { std::ofstream(dir / "a.tmp") << std::string(1000, 'x'); }
    { std::ofstream(dir / "sub" / "b.tmp") << std::string(500, 'y'); }
    UINT64 files = 0;
    CHECK(SystemCleaner::scanFolder(dir.wstring(), false, &files) == 1500);
    CHECK(files == 2);
    CHECK(fs::exists(dir / "a.tmp"));                                // scanning deletes nothing
    UINT64 removed = 0;
    CHECK(SystemCleaner::scanFolder(dir.wstring(), true, &removed) == 1500);
    CHECK(!fs::exists(dir / "a.tmp")); CHECK(!fs::exists(dir / "sub"));
    fs::remove_all(dir);

    SystemCleaner cleaner;                                            // background thread
    CHECK(cleaner.startScan());       // (a "second start while busy is refused" check would be timing dependent: see M07)
    SystemCleaner::Job job = SystemCleaner::Job::None;
    bool done = false;
    for (int i = 0; i < 400 && !done; ++i) {
        done = cleaner.takeFinished(job);
        if (!done) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    CHECK(done); CHECK(job == SystemCleaner::Job::Scan);
    CHECK(!cleaner.takeFinished(job));                                // reported only once
}

/* ---- T13 processes ---- */
static void testProcesses()
{
    std::cout << "T13 ProcessManager\n";
    const auto top = ProcessManager::topByMemory(5);
    CHECK(top.size() <= 5);
    for (size_t i = 1; i < top.size(); ++i) CHECK(top[i - 1].memory() >= top[i].memory());
    ProcessInfo a(42, L"test.exe", 3, 1000);
    ProcessInfo b(a);
    CHECK(b.pid() == 42 && b.name() == L"test.exe" && b.threads() == 3 && b.memory() == 1000);
}

}  // namespace tests
}  // namespace coretemp

int main()
{
    using namespace coretemp::tests;
    coretemp::tests::runLogicTests();
    testStrings(); testSettings(); testCsvLogger(); testPolymorphism(); testTemperatureSources();
    testExceptions(); testGuiData(); testCleaner(); testProcesses();
    std::cout << "\n" << Runner::checks << " checks, " << Runner::failures << " failed\n";
    return Runner::failures == 0 ? 0 : 1;
}
