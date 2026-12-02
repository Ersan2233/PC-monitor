#ifndef CORETEMP_CPUMONITOR_H
#define CORETEMP_CPUMONITOR_H

#include "Config.h"
#include "HardwareAccess.h"
#include "Monitor.h"
#include "PdhQuery.h"
#include "TemperatureReading.h"
#include "TemperatureSource.h"
#include "WinUtil.h"
#include <memory>
#include <string>
#include <vector>

namespace coretemp {

// Vereiste 4: 4. useful and correct inheritance (explain why)
// CpuMonitor is een Monitor: hij erft de naam en de interface init/sample/resetMinMax, waardoor
// MonitorHub hem net zo behandelt als alle andere monitors. De klasse voegt enkel toe wat CPU-
// specifiek is (topologie, identiteit, frequentie, belasting, temperatuurbron, vermogen).
class CpuMonitor : public Monitor {
public:
    struct Identity {
        std::wstring model, revision = L"--", lithography = L"--", cpuid, cache = L"--";
        bool amd = false, intel = false;
    };

    CpuMonitor();
    ~CpuMonitor() override;

    /* ---- Monitor interface ---- */
    void init(const std::wstring& exeDir) override;

    void sample() override;

    void resetMinMax() override;

    /* ---- read-only state ---- */
    // Vereiste 39: 39. at least 4 useful const references for functions
    // identity() geeft een const-referentie naar de CPU-gegevens (modelnaam, cache, ...), zodat
    // vijf strings niet bij elke aanroep gekopieerd worden. De functie is const, dus ze werkt ook
    // op een const object.
    const Identity& identity() const { return id_; }
    int  logicalCount() const { return logical_; }
    int  coreCount() const    { return cores_; }
    int  threadCount() const  { return threads_; }
    int  tjMax() const        { return source_ ? source_->tjMax() : 100; }
    const std::wstring& status() const { return status_; }
    // Vereiste 39: 39. at least 4 useful const references for functions
    // temps() geeft de GUI alleen-lezen toegang tot de temperatuurmetingen zonder de vector te
    // kopiëren.
    const std::vector<TemperatureReading>& temps() const { return temps_; }
    double totalLoad() const  { return totalLoad_; }
    double packagePower() const { return pkgPower_; }
    double vid() const        { return vid_; }

    /* average frequency (MHz) and load (%) of one physical core */
    void coreAverage(int core, double& mhz, double& load) const;

private:
    struct ProcPerf { LARGE_INTEGER idle, kernel, user, reserved1[2]; ULONG reserved2; };
    struct ProcPowerInfo { ULONG number, maxMhz, currentMhz, mhzLimit, maxIdle, curIdle; };
    using NtQsiFn = LONG (WINAPI*)(ULONG, PVOID, ULONG, PULONG);

    /* ---- topology / identity ---- */
    void readTopology();

    static int firstCpu(DWORD_PTR mask);

    void readCache();

    void readIdentity();

    /* ---- sensors: the temperature source is chosen at run time (polymorphism) ---- */
    void initSensors(const std::wstring& dir);

    std::unique_ptr<TemperatureSource> createAmdSource(const std::wstring& dir, std::wstring& notes);

    std::unique_ptr<TemperatureSource> createIntelSource(const std::wstring& dir, std::wstring& notes);

    void initIntelPower();

    void sampleTemperatures();

    void initFrequencyCounters();

    void samplePowerAndVid();

    void sampleLoadAndFrequency();

    /* ---- data ---- */
    Identity id_;
    int  logical_ = 0, cores_ = 0, threads_ = 0;
    std::vector<DWORD_PTR> masks_;
    std::wstring status_;

    std::vector<double>   load_, mhz_;
    std::vector<ProcPerf> prev_, cur_;
    bool   havePrev_ = false;
    double totalLoad_ = 0.0;
    std::vector<TemperatureReading> temps_;

    double     pkgPower_ = 0.0, vid_ = 0.0, energyUnit_ = 0.0;
    DWORD      prevEnergy_ = 0;
    ULONGLONG  prevEnergyTime_ = 0;

    NtQsiFn ntQuerySystemInformation_ = nullptr;

    PdhQuery freqQuery_;
    PDH_HCOUNTER freqPerf_ = nullptr, freqBase_ = nullptr;
    bool freqOk_ = false;

    // Vereiste 40: 40. 2 useful and correct smart pointers
    // std::unique_ptr: CpuMonitor is de enige eigenaar van zijn temperatuurbron (AMD, Intel of
    // ACPI, pas bij het opstarten gekozen) en die wordt automatisch vrijgegeven. std::shared_ptr:
    // de Intel-bron en de vermogen/VID-code gebruiken dezelfde MSR-lezer; het eigendom wordt
    // gedeeld en de driver wordt pas gesloten als de laatste gebruiker weg is.
    std::unique_ptr<TemperatureSource> source_;
    std::shared_ptr<IMsrReader>        msr_;
};

}  // namespace coretemp

#endif  // CORETEMP_CPUMONITOR_H
