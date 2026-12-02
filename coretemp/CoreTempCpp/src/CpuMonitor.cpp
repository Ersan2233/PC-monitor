#include "CpuMonitor.h"
#include "StringUtil.h"
#include <algorithm>
#include <cstring>
#include <powrprof.h>

namespace coretemp {

namespace {

/* CPUID wrapper. Own implementation because <intrin.h> and GCC's <cpuid.h>
 * both declare __cpuidex and clash in newer MinGW versions. */
inline void queryCpuid(int r[4], unsigned leaf, unsigned sub)
{
#ifdef _MSC_VER
    __cpuidex(r, static_cast<int>(leaf), static_cast<int>(sub));
#else
    unsigned a, b, c, d;
    __asm__ __volatile__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(leaf), "c"(sub));
    r[0] = static_cast<int>(a); r[1] = static_cast<int>(b);
    r[2] = static_cast<int>(c); r[3] = static_cast<int>(d);
#endif
}

}  // namespace

CpuMonitor::CpuMonitor() : Monitor(L"CPU") {}

CpuMonitor::~CpuMonitor() {}

void CpuMonitor::init(const std::wstring& exeDir)
{
    readTopology();
    readIdentity();
    initFrequencyCounters();
    ntQuerySystemInformation_ =
        getProc<NtQsiFn>(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
    initSensors(exeDir);
}

void CpuMonitor::sample()
{
    sampleLoadAndFrequency();
    sampleTemperatures();
}

void CpuMonitor::resetMinMax()
{
    for (auto& t : temps_) t.resetRange();
}

void CpuMonitor::coreAverage(int core, double& mhz, double& load) const
{
    mhz = 0; load = 0;
    int n = 0;
    for (int b = 0; b < logical_; ++b) {
        if (masks_[static_cast<size_t>(core)] & (static_cast<DWORD_PTR>(1) << b)) {
            mhz += mhz_[static_cast<size_t>(b)];
            load += load_[static_cast<size_t>(b)];
            ++n;
        }
    }
    if (n) { mhz /= n; load /= n; }
}

void CpuMonitor::readTopology()
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    logical_ = std::min(static_cast<int>(si.dwNumberOfProcessors), Config::kMaxCpus);

    DWORD len = 0;
    GetLogicalProcessorInformation(nullptr, &len);
    if (len) {
        std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> info(len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
        if (GetLogicalProcessorInformation(info.data(), &len)) {
            for (const auto& e : info) {
                if (e.Relationship == RelationProcessorCore && cores_ < Config::kMaxCpus) {
                    masks_.push_back(e.ProcessorMask);
                    ++cores_;
                    for (DWORD_PTR m = e.ProcessorMask; m; m &= m - 1) ++threads_;
                }
            }
        }
    }
    if (cores_ == 0) {
        cores_ = threads_ = logical_;
        for (int i = 0; i < logical_; ++i) masks_.push_back(static_cast<DWORD_PTR>(1) << i);
    }
    load_.assign(static_cast<size_t>(logical_), 0.0);
    mhz_.assign(static_cast<size_t>(logical_), 0.0);
    prev_.assign(static_cast<size_t>(logical_), ProcPerf{});
    cur_.assign(static_cast<size_t>(logical_), ProcPerf{});
}

int CpuMonitor::firstCpu(DWORD_PTR mask)
{
    for (int i = 0; i < 64; ++i) if (mask & (static_cast<DWORD_PTR>(1) << i)) return i;
    return 0;
}

void CpuMonitor::readCache()
{
    unsigned l2 = 0, l3 = 0;
    int r[4];
    if (id_.intel) {
        for (int i = 0; i < 16; ++i) {
            queryCpuid(r, 4, i);
            int type = r[0] & 0x1F;
            if (type == 0) break;
            int level = (r[0] >> 5) & 0x7;
            unsigned line = (static_cast<unsigned>(r[1]) & 0xFFF) + 1;
            unsigned part = ((static_cast<unsigned>(r[1]) >> 12) & 0x3FF) + 1;
            unsigned ways = ((static_cast<unsigned>(r[1]) >> 22) & 0x3FF) + 1;
            unsigned sets = static_cast<unsigned>(r[2]) + 1;
            unsigned kb = (line * part * ways * sets) / 1024;
            if (level == 2) l2 = kb; else if (level == 3) l3 = kb;
        }
    } else if (id_.amd) {
        queryCpuid(r, 0x80000000, 0);
        if (static_cast<unsigned>(r[0]) >= 0x80000006u) {
            queryCpuid(r, 0x80000006, 0);
            l2 = static_cast<unsigned>(r[2]) >> 16;
            l3 = (static_cast<unsigned>(r[3]) >> 18) * 512;
        }
    }
    if (l3 > 0)      id_.cache = (l3 >= 1024) ? str::format(L"L2:%uK L3:%.0fM", l2, l3 / 1024.0)
                                              : str::format(L"L2:%uK L3:%uK", l2, l3);
    else if (l2 > 0) id_.cache = str::format(L"L2:%uKB", l2);
    else             id_.cache = L"--";
}

void CpuMonitor::readIdentity()
{
    int r[4];
    char vendor[13];
    queryCpuid(r, 0, 0);
    std::memcpy(vendor, &r[1], 4);
    std::memcpy(vendor + 4, &r[3], 4);
    std::memcpy(vendor + 8, &r[2], 4);
    vendor[12] = 0;
    id_.amd   = std::strcmp(vendor, "AuthenticAMD") == 0;
    id_.intel = std::strcmp(vendor, "GenuineIntel") == 0;

    char brandBuf[49] = {};
    queryCpuid(r, 0x80000000, 0);
    if (static_cast<unsigned>(r[0]) >= 0x80000004u) {
        for (unsigned i = 0; i < 3; ++i) {
            queryCpuid(r, 0x80000002 + i, 0);
            std::memcpy(brandBuf + i * 16, r, 16);
        }
    }
    std::string brand(brandBuf);
    brand.erase(0, brand.find_first_not_of(' ') == std::string::npos ? brand.size() : brand.find_first_not_of(' '));
    auto pos = brand.find(" Processor");
    if (pos != std::string::npos) brand.erase(pos);

    queryCpuid(r, 1, 0);
    const unsigned eax = static_cast<unsigned>(r[0]);
    const unsigned stepping = eax & 0xF;
    unsigned fam = (eax >> 8) & 0xF, mod = (eax >> 4) & 0xF;
    if (fam == 0xF) { fam += (eax >> 20) & 0xFF; mod |= ((eax >> 16) & 0xF) << 4; }

    const wchar_t* code = L"";
    if (id_.amd && fam == 0x19) {
        if      (mod == 0x21) { code = L" (Vermeer)"; id_.revision = str::format(L"VMR-B%u", stepping); }
        else if (mod == 0x50) { code = L" (Cezanne)"; }
        else if (mod == 0x40 || mod == 0x44) { code = L" (Rembrandt)"; }
        else if (mod == 0x61) { code = L" (Raphael)"; }
        else if (mod == 0x01) { code = L" (Milan)"; }
        id_.lithography = mod >= 0x60 ? L"5 nm" : (mod >= 0x40 && mod < 0x50 ? L"6 nm" : L"7 nm");
    } else if (id_.amd && fam == 0x17) {
        if      (mod == 0x71) code = L" (Matisse)";
        else if (mod == 0x08) code = L" (Pinnacle Ridge)";
        else if (mod == 0x01) code = L" (Summit Ridge)";
        else if (mod == 0x60) code = L" (Renoir)";
        id_.lithography = mod == 0x01 ? L"14 nm" : (mod == 0x08 ? L"12 nm" : L"7 nm");
    }
    if (id_.revision == L"--") id_.revision = str::format(L"%02X/%02X/%u", fam, mod, stepping);

    id_.model = str::widen(brand.c_str()) + code;
    id_.cpuid = str::format(L"0x%X", eax);
    readCache();
}

void CpuMonitor::initSensors(const std::wstring& dir)
{
    std::wstring notes;
    if (id_.amd)        source_ = createAmdSource(dir, notes);
    else if (id_.intel) source_ = createIntelSource(dir, notes);
    const bool vendorSource = source_ != nullptr;
    if (!source_)       source_ = std::make_unique<AcpiThermalSource>();   // needs no driver
    temps_.assign(source_->sensorCount(), TemperatureReading());
    status_ = source_->description();
    if (!vendorSource && !notes.empty()) status_ += L" (" + notes + L")";
}

std::unique_ptr<TemperatureSource> CpuMonitor::createAmdSource(const std::wstring& dir, std::wstring& notes)
{
    try {
        auto pawn = std::make_shared<PawnIoModule>();
        pawn->open(dir, L"AMDFamily17.bin");
        auto src = std::make_unique<AmdTctlSource>(pawn, L"PawnIO");
        if (src->probe()) return src;
    } catch (const HardwareException& e) {
        notes = str::widen(e.what());
    }
    try {
        auto ring0 = std::make_shared<WinRing0>();
        ring0->open(dir);
        auto src = std::make_unique<AmdTctlSource>(ring0, L"WinRing0");
        if (src->probe()) return src;
    } catch (const HardwareException& e) {
        if (notes.empty()) notes = str::widen(e.what());
    }
    return nullptr;
}

std::unique_ptr<TemperatureSource> CpuMonitor::createIntelSource(const std::wstring& dir, std::wstring& notes)
{
    std::vector<int> cpus;
    for (DWORD_PTR mask : masks_) cpus.push_back(firstCpu(mask));
    try {
        auto pawn = std::make_shared<PawnIoModule>();
        pawn->open(dir, L"IntelMSR.bin");
        auto src = std::make_unique<IntelDtsSource>(pawn, cpus, L"PawnIO");
        if (src->probe()) { msr_ = src->reader(); initIntelPower(); return src; }
    } catch (const HardwareException& e) {
        notes = str::widen(e.what());
    }
    try {
        auto ring0 = std::make_shared<WinRing0>();
        ring0->open(dir);
        auto src = std::make_unique<IntelDtsSource>(ring0, cpus, L"WinRing0");
        if (src->probe()) { msr_ = src->reader(); initIntelPower(); return src; }
    } catch (const HardwareException& e) {
        if (notes.empty()) notes = str::widen(e.what());
    }
    return nullptr;
}

void CpuMonitor::initIntelPower()
{
    DWORD lo = 0, hi = 0;
    if (msr_->readMsr(0x606, lo, hi, 1)) {            // MSR_RAPL_POWER_UNIT
        unsigned esu = (lo >> 8) & 0x1F;
        energyUnit_ = esu > 0 ? 1.0 / static_cast<double>(1u << esu) : 1.0 / 65536.0;
    } else {
        energyUnit_ = 1.0 / 65536.0;
    }
}

void CpuMonitor::sampleTemperatures()
{
    if (source_) source_->read(temps_);
}

void CpuMonitor::initFrequencyCounters()
{
    if (!freqQuery_.open()) return;
    if (!freqQuery_.add(L"\\Processor Information(*)\\% Processor Performance", freqPerf_)) return;
    if (!freqQuery_.add(L"\\Processor Information(*)\\Processor Frequency", freqBase_)) return;
    freqQuery_.collect();
    freqOk_ = true;
}

void CpuMonitor::samplePowerAndVid()
{
    if (!msr_) return;   // only Intel CPUs expose package power / VID through MSRs
    DWORD lo = 0, hi = 0;
    if (energyUnit_ > 0.0 && msr_->readMsr(0x611, lo, hi, 1)) {
        ULONGLONG now = GetTickCount64();
        if (prevEnergyTime_ > 0 && now > prevEnergyTime_) {
            DWORD delta = lo - prevEnergy_;
            double dt = static_cast<double>(now - prevEnergyTime_) / 1000.0;
            if (dt > 0.1) pkgPower_ = (static_cast<double>(delta) * energyUnit_) / dt;
        }
        prevEnergy_ = lo;
        prevEnergyTime_ = now;
    }
    if (msr_->readMsr(0x198, lo, hi, 1)) {
        double v = static_cast<double>(hi & 0xFFFF) / 8192.0;
        if (v <= 0.2 || v >= 2.5) v = static_cast<double>((lo >> 8) & 0xFF) * 0.0125;
        if (v > 0.2 && v < 2.5) vid_ = v;
    }
}

void CpuMonitor::sampleLoadAndFrequency()
{
    if (ntQuerySystemInformation_) {
        ULONG len = 0;
        if (ntQuerySystemInformation_(8, cur_.data(), static_cast<ULONG>(sizeof(ProcPerf) * cur_.size()), &len) == 0) {
            if (havePrev_) {
                for (size_t i = 0; i < cur_.size(); ++i) {
                    double idle = static_cast<double>(cur_[i].idle.QuadPart - prev_[i].idle.QuadPart);
                    double busy = static_cast<double>(cur_[i].kernel.QuadPart - prev_[i].kernel.QuadPart) +
                                  static_cast<double>(cur_[i].user.QuadPart - prev_[i].user.QuadPart);
                    double l = busy > 0 ? 100.0 * (1.0 - idle / busy) : 0.0;
                    load_[i] = std::clamp(l, 0.0, 100.0);
                }
            }
            prev_ = cur_;
            havePrev_ = true;
        }
    }

    bool got = false;
    if (freqOk_ && freqQuery_.collect()) {
        std::vector<double> perf(Config::kMaxCpus, 0.0), base(Config::kMaxCpus, 0.0);
        auto fill = [](const std::vector<PdhItem>& items, std::vector<double>& dst) {
            for (const auto& it : items) {
                size_t comma = it.name.find(L',');
                if (comma == std::wstring::npos || it.name.find(L"_Total") != std::wstring::npos) continue;
                int n = _wtoi(it.name.c_str() + comma + 1);
                if (n >= 0 && n < Config::kMaxCpus) dst[static_cast<size_t>(n)] = it.value;
            }
        };
        auto ip = PdhQuery::items(freqPerf_);
        auto ib = PdhQuery::items(freqBase_);
        if (!ip.empty() && !ib.empty()) {
            fill(ip, perf);
            fill(ib, base);
            for (size_t i = 0; i < mhz_.size(); ++i) {
                mhz_[i] = base[i] * perf[i] / 100.0;
                if (mhz_[i] > 0) got = true;
            }
        }
    }

    totalLoad_ = 0.0;
    if (logical_ > 0) {
        for (double l : load_) totalLoad_ += l;
        totalLoad_ /= static_cast<double>(logical_);
    }

    if (!got) {   // fallback when the PDH frequency counters are missing
        std::vector<ProcPowerInfo> ppi(static_cast<size_t>(logical_));
        if (CallNtPowerInformation(ProcessorInformation, nullptr, 0, ppi.data(),
                                   static_cast<ULONG>(sizeof(ProcPowerInfo) * ppi.size())) == 0)
            for (size_t i = 0; i < ppi.size(); ++i) mhz_[i] = static_cast<double>(ppi[i].currentMhz);
    }
    samplePowerAndVid();
}

}  // namespace coretemp
