// TemperatureSource.h - where the CPU temperature comes from (strategy pattern)
#ifndef CORETEMP_TEMPERATURESOURCE_H
#define CORETEMP_TEMPERATURESOURCE_H

#include "HardwareAccess.h"
#include "PdhQuery.h"
#include "TemperatureReading.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace coretemp {

// Vereiste 8: 8. useful and correct abstract base class
// TemperatureSource is een abstracte interface: 'iets dat een lijst temperatuurmetingen kan
// invullen'. AMD, Intel en ACPI meten totaal verschillend, maar CpuMonitor praat enkel met deze
// interface.
class TemperatureSource {
public:
    virtual ~TemperatureSource();

    // Vereiste 9: 9. useful and correct virtual function
    // read() is zuiver virtueel: elk sensortype leest zijn eigen hardware. description(), tjMax()
    // en sensorCount() zijn virtueel met een standaardwaarde die enkel sommige bronnen
    // overschrijven.
    virtual void read(std::vector<TemperatureReading>& out) = 0;
    virtual std::wstring description() const = 0;
    virtual std::size_t sensorCount() const { return 1; }
    virtual int tjMax() const { return 100; }
};

/* AMD Zen: package temperature (Tctl) from the System Management Network */
// Vereiste 59: 59. project that communicates (e.g. UART, BT) with hardware
// Dit is echte hardwarecommunicatie: het programma vraagt de processor zelf naar zijn temperatuur
// (AMD: register 0x59800 van het System Management Network, Intel: MSR 0x19C digitale thermische
// sensor) via een kerneldriver, en leest de NVMe/SATA-schijven (SMART-IOCTL's) en de videokaart
// (NVML) uit.
class AmdTctlSource final : public TemperatureSource {
public:
    AmdTctlSource(std::shared_ptr<ISmnReader> reader, std::wstring driverName);

    bool probe();   // true when a plausible temperature can be read
    void read(std::vector<TemperatureReading>& out) override;
    std::wstring description() const override;
    int tjMax() const override { return 95; }

private:
    bool readTctl(double& celsius);

    std::shared_ptr<ISmnReader> reader_;
    std::wstring driver_;
};

/* Intel: digital thermal sensor (DTS) of every physical core via MSR 0x19C */
class IntelDtsSource final : public TemperatureSource {
public:
    IntelDtsSource(std::shared_ptr<IMsrReader> reader, std::vector<int> cpus, std::wstring driverName);

    bool probe();   // true when MSR 0x19C can be read
    void read(std::vector<TemperatureReading>& out) override;
    std::wstring description() const override;
    std::size_t sensorCount() const override { return cpus_.size(); }
    int tjMax() const override { return tjMax_; }

    const std::shared_ptr<IMsrReader>& reader() const { return reader_; }

private:
    std::shared_ptr<IMsrReader> reader_;
    std::vector<int> cpus_;      // one logical CPU per physical core
    std::wstring driver_;
    int tjMax_;
};

/* Any PC: ACPI thermal zones through the Windows performance counters (no driver needed) */
class AcpiThermalSource final : public TemperatureSource {
public:
    AcpiThermalSource();

    void read(std::vector<TemperatureReading>& out) override;
    std::wstring description() const override;

private:
    PdhQuery query_;
    PDH_HCOUNTER counter_;
    bool available_;
};

}  // namespace coretemp

#endif  // CORETEMP_TEMPERATURESOURCE_H
