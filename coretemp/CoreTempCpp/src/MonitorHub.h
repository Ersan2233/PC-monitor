// MonitorHub.h - owns all monitors and drives them through the Monitor interface
#ifndef CORETEMP_MONITORHUB_H
#define CORETEMP_MONITORHUB_H

#include "Monitor.h"
#include "SmbiosInfo.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace coretemp {

class CpuMonitor;
class GpuMonitor;
class StorageMonitor;
class SystemMonitor;

// Vereiste 6: 6. useful and correct object composition (explain why)
// MonitorHub is samengesteld uit zijn monitors: hij maakt ze, bezit ze (std::unique_ptr) en ze
// leven en sterven met de hub ('has-a'). MainWindow heeft gewoon één hub in plaats van vier
// monitors en hun init/sample/reset-volgorde zelf te beheren; een vijfde monitor toevoegen betekent
// enkel de hub aanpassen.
class MonitorHub {
public:
    explicit MonitorHub(bool createHardwareMonitors = true);
    MonitorHub(const MonitorHub&) = delete;
    MonitorHub& operator=(const MonitorHub&) = delete;
    ~MonitorHub();

    void add(std::unique_ptr<Monitor> monitor);      // also used by the unit tests (fake monitors)
    void initAll(const std::wstring& exeDir);
    void sampleAll();
    void resetAll();
    void setIntervalAll(int ms);

    std::size_t count() const { return monitors_.size(); }
    const Monitor& at(std::size_t index) const { return *monitors_.at(index); }

    /* typed access for the user interface (only valid when created with hardware monitors) */
    CpuMonitor&     cpu() const { return *cpu_; }
    GpuMonitor&     gpu() const { return *gpu_; }
    StorageMonitor& storage() const { return *storage_; }
    SystemMonitor&  system() const { return *system_; }
    const SmbiosInfo& smbios() const { return smbios_; }

private:
    // Vereiste 45: 45. useful container class
    // Een std::vector bewaart de monitors: het aantal is niet vast, de vector bewaart de volgorde
    // (init/sample-volgorde), groeit met add() en kan met een range-based for doorlopen worden.
    // Andere containers: std::array (Theme::all, Config::kRefreshChoices) en std::vector in de
    // monitors.
    std::vector<std::unique_ptr<Monitor>> monitors_;
    // Vereiste 46: 46. useful usage of nullptr
    // De getypeerde pointers bezitten niets (de vector doet dat); ze starten als nullptr, zodat een
    // hub zonder hardwaremonitors (unit tests) herkenbaar is en er nooit hangende pointers bestaan.
    CpuMonitor*     cpu_ = nullptr;
    GpuMonitor*     gpu_ = nullptr;
    StorageMonitor* storage_ = nullptr;
    SystemMonitor*  system_ = nullptr;
    SmbiosInfo      smbios_;
};

}  // namespace coretemp

#endif  // CORETEMP_MONITORHUB_H
