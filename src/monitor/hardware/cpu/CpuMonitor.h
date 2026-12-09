#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// CpuMonitor.h - CPU monitor: topology, identity, temperatures, load, frequency and power.

#include "core/Platform.h"
#include "core/Constants.h"
#include "core/StringUtils.h"
#include "core/Win32Handles.h"
#include "core/PdhQuery.h"
#include "hardware/cpu/CpuId.h"
#include "hardware/drivers/HardwareInterfaces.h"
#include "hardware/drivers/PawnIoModule.h"
#include "hardware/drivers/WinRing0.h"

namespace ct {

/* ======================================================================
 *  CPU monitor: topology, identity, temperatures, load, frequency, power
 * ====================================================================== */
// Vereiste 6: useful and correct object composition (explain why)
// Vereiste 27: useful proven (dynamic) polymorphism
// CpuMonitor composes the sensor backends and calls readMsr/readSmn through
// IMsrReader/ISmnReader pointers, allowing either concrete driver to be used.
class CpuMonitor {
public:
    enum class Mode { None, Amd, Intel, Acpi };

    struct Temp {
        double now = 0, min = 1e9, max = -1e9;
        bool   ok = false;
        int    cpu = 0;          // logical CPU used for the MSR read (Intel)
    };

    struct Identity {
        std::wstring model, revision = L"--", lithography = L"--", cpuid, cache = L"--";
        bool amd = false, intel = false;
    };

    /* ---- lifecycle ---- */
    void init(const std::wstring& exeDir)
    {
        readTopology();
        readIdentity();
        initFrequencyCounters();
        ntQuerySystemInformation_ =
            getProc<NtQsiFn>(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
        initSensors(exeDir);
    }

    void sample()
    {
        sampleLoadAndFrequency();
        sampleTemperatures();
    }

    void resetMinMax()
    {
        for (auto& t : temps_) { t.min = 1e9; t.max = -1e9; }
    }

    /* ---- read-only state ---- */
    const Identity& identity() const { return id_; }
    int  logicalCount() const { return logical_; }
    int  coreCount() const    { return cores_; }
    int  threadCount() const  { return threads_; }
    int  tjMax() const        { return tjmax_; }
    Mode mode() const         { return mode_; }
    const std::wstring& status() const { return status_; }
    const std::vector<Temp>& temps() const { return temps_; }
    double totalLoad() const  { return totalLoad_; }
    double packagePower() const { return pkgPower_; }
    double vid() const        { return vid_; }

    /* average frequency (MHz) and load (%) of one physical core */
    void coreAverage(int core, double& mhz, double& load) const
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

private:
    struct ProcPerf { LARGE_INTEGER idle, kernel, user, reserved1[2]; ULONG reserved2; };
    struct ProcPowerInfo { ULONG number, maxMhz, currentMhz, mhzLimit, maxIdle, curIdle; };
    using NtQsiFn = LONG (WINAPI*)(ULONG, PVOID, ULONG, PULONG);

    /* ---- topology ---- */
    void readTopology()
    {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        logical_ = std::min(static_cast<int>(si.dwNumberOfProcessors), MAX_CPUS);

        DWORD len = 0;
        GetLogicalProcessorInformation(nullptr, &len);
        if (len) {
            std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> info(len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
            if (GetLogicalProcessorInformation(info.data(), &len)) {
                for (const auto& e : info) {
                    if (e.Relationship == RelationProcessorCore && cores_ < MAX_CPUS) {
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

    static int firstCpu(DWORD_PTR mask)
    {
        for (int i = 0; i < 64; ++i) if (mask & (static_cast<DWORD_PTR>(1) << i)) return i;
        return 0;
    }

    /* ---- identity ---- */
    void readCache()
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

    void readIdentity()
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

    /* ---- sensor back-ends ---- */
    void initFrequencyCounters()
    {
        if (!freqQuery_.open()) return;
        if (!freqQuery_.add(L"\\Processor Information(*)\\% Processor Performance", freqPerf_)) return;
        if (!freqQuery_.add(L"\\Processor Information(*)\\Processor Frequency", freqBase_)) return;
        freqQuery_.collect();
        freqOk_ = true;
    }

    bool readTctl(double& out)
    {
        DWORD v = 0;
        if (!smn_ || !smn_->readSmn(0x00059800, v)) return false;
        double t = static_cast<double>((v >> 21) & 0x7FF) * 0.125;
        if (v & 0x80000) t -= 49.0;
        if (t < 1.0 || t > 150.0) return false;
        out = t;
        return true;
    }

    bool openAmd(const std::wstring& dir)
    {
        double probe;
        auto pawn = std::make_unique<PawnIoModule>();
        if (pawn->open(dir, L"AMDFamily17.bin")) {
            smn_ = pawn.get();
            if (readTctl(probe)) { pawn_ = std::move(pawn); via_ = L"PawnIO"; return true; }
            smn_ = nullptr;
        }
        auto ring0 = std::make_unique<WinRing0>();
        if (ring0->open(dir)) {
            smn_ = ring0.get();
            if (readTctl(probe)) { ring0_ = std::move(ring0); via_ = L"WinRing0"; return true; }
            smn_ = nullptr;
        }
        return false;
    }

    bool openIntel(const std::wstring& dir)
    {
        DWORD lo = 0, hi = 0;
        auto pawn = std::make_unique<PawnIoModule>();
        if (pawn->open(dir, L"IntelMSR.bin") && pawn->readMsr(0x19C, lo, hi, 1)) {
            msr_ = pawn.get(); pawn_ = std::move(pawn); via_ = L"PawnIO";
            return true;
        }
        auto ring0 = std::make_unique<WinRing0>();
        if (ring0->open(dir) && ring0->readMsr(0x19C, lo, hi, 1)) {
            msr_ = ring0.get(); ring0_ = std::move(ring0); via_ = L"WinRing0";
            return true;
        }
        return false;
    }

    void initAcpi()
    {
        if (!thermalQuery_.open()) return;
        if (thermalQuery_.add(L"\\Thermal Zone Information(*)\\Temperature", thermalCounter_))
            thermalOk_ = true;
    }

    void initSensors(const std::wstring& dir)
    {
        temps_.assign(1, Temp{});
        if (id_.amd) {
            if (openAmd(dir)) {
                mode_ = Mode::Amd;
                tjmax_ = 95;
                status_ = str::format(L"Sensor: AMD Tctl via %ls", via_);
            }
        } else if (id_.intel && openIntel(dir)) {
            DWORD lo = 0, hi = 0;
            if (msr_->readMsr(0x1A2, lo, hi, 1)) {
                int t = static_cast<int>((lo >> 16) & 0xFF);
                if (t > 0) tjmax_ = t;
            }
            if (msr_->readMsr(0x606, lo, hi, 1)) {
                unsigned esu = (lo >> 8) & 0x1F;
                energyUnit_ = esu > 0 ? 1.0 / static_cast<double>(1u << esu) : 1.0 / 65536.0;
            } else {
                energyUnit_ = 1.0 / 65536.0;
            }
            mode_ = Mode::Intel;
            temps_.assign(static_cast<size_t>(cores_), Temp{});
            for (int i = 0; i < cores_; ++i) temps_[static_cast<size_t>(i)].cpu = firstCpu(masks_[static_cast<size_t>(i)]);
            status_ = str::format(L"Sensor: Intel DTS via %ls", via_);
        }
        if (mode_ == Mode::None) {
            initAcpi();
            mode_ = Mode::Acpi;
            status_ = L"Sensor: ACPI Thermal Zone";
        }
    }

    /* ---- sampling ---- */
    void sampleTemperatures()
    {
        for (auto& t : temps_) t.ok = false;

        if (mode_ == Mode::Amd) {
            double t;
            if (readTctl(t)) { temps_[0].now = t; temps_[0].ok = true; }
        } else if (mode_ == Mode::Intel) {
            for (auto& tr : temps_) {
                DWORD lo = 0, hi = 0;
                if (msr_->readMsr(0x19C, lo, hi, static_cast<DWORD_PTR>(1) << tr.cpu) && (lo & 0x80000000u)) {
                    tr.now = static_cast<double>(tjmax_ - static_cast<int>((lo >> 16) & 0x7F));
                    tr.ok = true;
                }
            }
        } else if (mode_ == Mode::Acpi && thermalOk_ && thermalQuery_.collect()) {
            double best = -1;
            for (const auto& item : PdhQuery::items(thermalCounter_))
                best = std::max(best, item.value - 273.15);
            if (best > 0) { temps_[0].now = best; temps_[0].ok = true; }
        }

        for (auto& t : temps_) {
            if (!t.ok) continue;
            t.min = std::min(t.min, t.now);
            t.max = std::max(t.max, t.now);
        }
    }

    void samplePowerAndVid()
    {
        if (mode_ != Mode::Intel || !msr_) return;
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

    void sampleLoadAndFrequency()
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
            std::vector<double> perf(MAX_CPUS, 0.0), base(MAX_CPUS, 0.0);
            auto fill = [](const std::vector<PdhItem>& items, std::vector<double>& dst) {
                for (const auto& it : items) {
                    size_t comma = it.name.find(L',');
                    if (comma == std::wstring::npos || it.name.find(L"_Total") != std::wstring::npos) continue;
                    int n = _wtoi(it.name.c_str() + comma + 1);
                    if (n >= 0 && n < MAX_CPUS) dst[static_cast<size_t>(n)] = it.value;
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

    /* ---- data ---- */
    Identity id_;
    int  logical_ = 0, cores_ = 0, threads_ = 0;
    std::vector<DWORD_PTR> masks_;
    Mode mode_ = Mode::None;
    int  tjmax_ = 100;
    std::wstring status_;
    std::wstring via_;

    std::vector<double>   load_, mhz_;
    std::vector<ProcPerf> prev_, cur_;
    bool   havePrev_ = false;
    double totalLoad_ = 0.0;
    std::vector<Temp> temps_;

    double     pkgPower_ = 0.0, vid_ = 0.0, energyUnit_ = 0.0;
    DWORD      prevEnergy_ = 0;
    ULONGLONG  prevEnergyTime_ = 0;

    NtQsiFn ntQuerySystemInformation_ = nullptr;

    PdhQuery freqQuery_;
    PDH_HCOUNTER freqPerf_ = nullptr, freqBase_ = nullptr;
    bool freqOk_ = false;
    PdhQuery thermalQuery_;
    PDH_HCOUNTER thermalCounter_ = nullptr;
    bool thermalOk_ = false;

    std::unique_ptr<PawnIoModule> pawn_;
    std::unique_ptr<WinRing0>     ring0_;
    ISmnReader* smn_ = nullptr;
    IMsrReader* msr_ = nullptr;
};

}  // namespace ct
