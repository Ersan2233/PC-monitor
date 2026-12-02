#include "CsvLogger.h"

#include <ctime>
#include <filesystem>
#include <stdexcept>

namespace coretemp {

CsvLogger::CsvLogger() : file_(), path_() {}

CsvLogger::~CsvLogger() { stop(); }

// Vereiste 47: 47. useful usage of (modern) file-I/O
// Modern bestands-I/O: std::ofstream (sluit zichzelf, RAII) met een std::filesystem::path, zodat
// ook Windows-paden met speciale tekens werken. Geen FILE*, fopen of fclose. De hoofdregel van de
// CSV wordt enkel geschreven als het bestand nog leeg is.
void CsvLogger::start(const std::wstring& path)
{
    stop();
    namespace fs = std::filesystem;
    const fs::path target(path);
    std::error_code ec;
    const bool needsHeader = !fs::exists(target, ec) || fs::file_size(target, ec) == 0;
    file_.open(target, std::ios::out | std::ios::app);
    if (!file_) throw std::runtime_error("cannot open the log file");
    path_ = path;
    if (needsHeader)
        file_ << "time,cpu_temp_c,cpu_load_pct,cpu_power_w,gpu_temp_c,gpu_load_pct,ram_pct\n";
    file_.flush();
}

void CsvLogger::stop()
{
    if (file_.is_open()) file_.close();
}

void CsvLogger::onSnapshot(const SensorSnapshot& s)
{
    if (!file_.is_open()) return;
    const std::time_t now = std::time(nullptr);
    char stamp[32] = {};
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    // the friend operator<< of TemperatureReading prints a temperature (or nothing when invalid)
    file_ << stamp << ',' << s.cpuTemp << ',' << static_cast<int>(s.cpuLoadPercent + 0.5) << ','
          << static_cast<int>(s.cpuPowerWatt + 0.5) << ',' << s.gpuTemp << ','
          << static_cast<int>(s.gpuLoadPercent + 0.5) << ',' << static_cast<int>(s.ramPercent + 0.5) << '\n';
    file_.flush();
}

}  // namespace coretemp
