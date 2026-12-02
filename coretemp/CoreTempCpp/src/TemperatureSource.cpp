#include "TemperatureSource.h"

#include "StringUtil.h"

#include <algorithm>

namespace coretemp {

TemperatureSource::~TemperatureSource() {}

/* ---- AMD ---- */
AmdTctlSource::AmdTctlSource(std::shared_ptr<ISmnReader> reader, std::wstring driverName)
    : reader_(std::move(reader)), driver_(std::move(driverName))
{
}

bool AmdTctlSource::readTctl(double& celsius)
{
    DWORD v = 0;
    if (!reader_ || !reader_->readSmn(0x00059800, v)) return false;
    double t = static_cast<double>((v >> 21) & 0x7FF) * 0.125;
    if (v & 0x80000) t -= 49.0;
    if (t < 1.0 || t > 150.0) return false;
    celsius = t;
    return true;
}

bool AmdTctlSource::probe()
{
    double ignored = 0.0;
    return readTctl(ignored);
}

void AmdTctlSource::read(std::vector<TemperatureReading>& out)
{
    double t = 0.0;
    if (out.empty()) return;
    if (readTctl(t)) out[0].update(t); else out[0].invalidate();
}

std::wstring AmdTctlSource::description() const
{
    return str::format(L"Sensor: AMD Tctl via %ls", driver_);
}

/* ---- Intel ---- */
IntelDtsSource::IntelDtsSource(std::shared_ptr<IMsrReader> reader, std::vector<int> cpus, std::wstring driverName)
    : reader_(std::move(reader)), cpus_(std::move(cpus)), driver_(std::move(driverName)), tjMax_(100)
{
    DWORD lo = 0, hi = 0;
    if (reader_ && reader_->readMsr(0x1A2, lo, hi, 1)) {   // MSR_TEMPERATURE_TARGET
        const int t = static_cast<int>((lo >> 16) & 0xFF);
        if (t > 0) tjMax_ = t;
    }
}

bool IntelDtsSource::probe()
{
    DWORD lo = 0, hi = 0;
    return reader_ && reader_->readMsr(0x19C, lo, hi, 1);
}

void IntelDtsSource::read(std::vector<TemperatureReading>& out)
{
    for (std::size_t i = 0; i < cpus_.size() && i < out.size(); ++i) {
        DWORD lo = 0, hi = 0;
        const DWORD_PTR mask = static_cast<DWORD_PTR>(1) << cpus_[i];
        if (reader_->readMsr(0x19C, lo, hi, mask) && (lo & 0x80000000u))   // bit 31 = reading valid
            out[i].update(static_cast<double>(tjMax_ - static_cast<int>((lo >> 16) & 0x7F)));
        else
            out[i].invalidate();
    }
}

std::wstring IntelDtsSource::description() const
{
    return str::format(L"Sensor: Intel DTS via %ls", driver_);
}

/* ---- ACPI ---- */
AcpiThermalSource::AcpiThermalSource() : query_(), counter_(nullptr), available_(false)
{
    if (query_.open()) available_ = query_.add(L"\\Thermal Zone Information(*)\\Temperature", counter_);
}

void AcpiThermalSource::read(std::vector<TemperatureReading>& out)
{
    if (out.empty()) return;
    if (!available_ || !query_.collect()) { out[0].invalidate(); return; }
    double best = -1.0;
    for (const auto& item : PdhQuery::items(counter_)) best = std::max(best, item.value - 273.15);
    if (best > 0.0) out[0].update(best); else out[0].invalidate();
}

std::wstring AcpiThermalSource::description() const
{
    return L"Sensor: ACPI Thermal Zone";
}

}  // namespace coretemp
