#include "MonitorHub.h"

#include "CpuMonitor.h"
#include "GpuMonitor.h"
#include "StorageMonitor.h"
#include "SystemMonitor.h"

namespace coretemp {

MonitorHub::MonitorHub(bool createHardwareMonitors)
    : monitors_(), cpu_(nullptr), gpu_(nullptr), storage_(nullptr), system_(nullptr), smbios_()
{
    if (!createHardwareMonitors) return;
    monitors_.reserve(4);
    // Vereiste 41: 41. dynamic memory allocation (new)
    // De monitors worden met new aangemaakt en meteen aan een unique_ptr in de vector gegeven,
    // zodat er precies één eigenaar is en de delete automatisch gebeurt.
    cpu_ = new CpuMonitor();
    monitors_.emplace_back(cpu_);
    gpu_ = new GpuMonitor();
    monitors_.emplace_back(gpu_);
    storage_ = new StorageMonitor();
    monitors_.emplace_back(storage_);
    system_ = new SystemMonitor();
    monitors_.emplace_back(system_);
}

// Vereiste 42: 42. dynamic memory removing (delete or kill children)
// Het vernietigen van de vector vernietigt elke unique_ptr, die delete aanroept op elke monitor via
// de virtuele destructor van Monitor (zo draaien de destructors van CpuMonitor, GpuMonitor, ...
// echt).
MonitorHub::~MonitorHub() {}

void MonitorHub::add(std::unique_ptr<Monitor> monitor)
{
    monitors_.push_back(std::move(monitor));
}

void MonitorHub::initAll(const std::wstring& exeDir)
{
    for (auto& monitor : monitors_) monitor->init(exeDir);
    if (cpu_ != nullptr) smbios_.read();
}

// Vereiste 5: 5. useful and correct polymorphism (explain why)
// De lus kent enkel de basisklasse Monitor. Welke sample() draait (CPU-registers, NVML, schijf-
// IOCTL's, prestatietellers) wordt tijdens het uitvoeren bepaald door het echte type van elk
// object. Zo volstaat voor MainWindow één lus voor alle monitors.
// Vereiste 27: 27. useful proven (dynamic) polymorphism
// Bewezen in de unit tests (tests/tests.cpp, testgeval T08): nep-monitors van verschillende types
// zitten in dezelfde hub en elk voert zijn eigen sample() uit via dezelfde basispointer
// (FakeMonitor telt samples, FakeCounterMonitor telt telkens +10).
void MonitorHub::sampleAll()
{
    for (auto& monitor : monitors_) monitor->sample();
}

void MonitorHub::resetAll()
{
    for (auto& monitor : monitors_) monitor->resetMinMax();
}

void MonitorHub::setIntervalAll(int ms)
{
    for (auto& monitor : monitors_) monitor->setIntervalMs(ms);
}

}  // namespace coretemp
