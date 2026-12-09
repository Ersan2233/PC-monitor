#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// GpuMonitor.h - GPU monitor: DXGI adapter selection + vendor library + PDH counters.

#include "core/Platform.h"
#include "core/ComPtr.h"
#include "core/PdhQuery.h"
#include "core/StringUtils.h"
#include "hardware/gpu/GpuStats.h"
#include "hardware/gpu/NvmlBackend.h"
#include "hardware/gpu/AdlBackend.h"

namespace ct {

/* ======================================================================
 *  GPU monitor: picks the adapter (DXGI), then uses the vendor library
 *  (NVML / ADL) for sensors and the Windows GPU counters (PDH) for load
 *  and VRAM. The PDH part works on NVIDIA, AMD and Intel (also iGPUs).
 * ====================================================================== */
class GpuMonitor {
public:
    void init()
    {
        initDxgi();
        if (!g_.found) return;
        if (!nvml_.init(g_)) adl_.init(g_);
        initCounters();

        if (nvml_.active())                  g_.note = L"GPU sensors: NVIDIA NVML";
        else if (adl_.active())              g_.note = L"GPU sensors: AMD ADL";
        else if (g_.vendorId == 0x10DE)      g_.note = L"Temp sensor: NVIDIA NVML unavailable.";
        else                                 g_.note = L"GPU temp sensor unavailable.";
    }

    void sample()
    {
        if (!g_.found) return;
        if (nvml_.active()) {
            nvml_.sample(g_);
        } else {
            g_.loadOk = g_.usedOk = g_.memLoadOk = false;
            if (adl_.active()) adl_.sample(g_);
        }
        sampleCounters();
    }

    void resetMinMax() { g_.tmin = 1e9; g_.tmax = -1e9; }
    const GpuStats& stats() const { return g_; }

private:
    void initDxgi()
    {
        ComPtr<IDXGIFactory1> factory;
        if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(factory.put()))) || !factory)
            return;

        UINT64 bestDedicated = 0, bestShared = 0;
        ComPtr<IDXGIAdapter1> bestAdapter;
        for (UINT i = 0;; ++i) {
            ComPtr<IDXGIAdapter1> adapter;
            if (factory->EnumAdapters1(i, adapter.put()) != S_OK) break;
            DXGI_ADAPTER_DESC1 d;
            if (FAILED(adapter->GetDesc1(&d)) || (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) continue;

            /* biggest dedicated VRAM wins; iGPU-only PCs fall back to shared memory */
            if (!g_.found || d.DedicatedVideoMemory > bestDedicated ||
                (d.DedicatedVideoMemory == bestDedicated && d.SharedSystemMemory > bestShared)) {
                bestDedicated = d.DedicatedVideoMemory;
                bestShared    = d.SharedSystemMemory;
                g_.found    = true;
                g_.name     = d.Description;
                g_.vendorId = d.VendorId;
                g_.vram     = d.DedicatedVideoMemory;
                g_.luid     = d.AdapterLuid;
                bestAdapter.reset();
                bestAdapter = std::move(adapter);   // keep the winner alive for the driver query
            }
        }
        if (!g_.found) return;

        switch (g_.vendorId) {
        case 0x10DE: g_.vendor = L"NVIDIA"; break;
        case 0x1002: g_.vendor = L"AMD";    break;
        case 0x8086: g_.vendor = L"Intel";  break;
        default:     g_.vendor = str::format(L"0x%04X", g_.vendorId);
        }
        g_.luidStr = str::lower(str::format(L"luid_0x%08lx_0x%08lx",
                                            static_cast<unsigned long>(g_.luid.HighPart),
                                            static_cast<unsigned long>(g_.luid.LowPart)));

        /* generic driver version (works for every vendor) */
        if (bestAdapter) {
            LARGE_INTEGER umd{};
            if (SUCCEEDED(bestAdapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd)))
                g_.driver = str::format(L"%u.%u.%u.%u", HIWORD(umd.HighPart), LOWORD(umd.HighPart),
                                        HIWORD(umd.LowPart), LOWORD(umd.LowPart));
        }
    }

    void initCounters()
    {
        if (!query_.open()) return;
        engineOk_ = query_.add(L"\\GPU Engine(*)\\Utilization Percentage", engine_);
        memoryOk_ = query_.add(L"\\GPU Adapter Memory(*)\\Dedicated Usage", memory_);
        query_.collect();
    }

    void sampleCounters()
    {
        if (g_.luidStr.empty() || !query_ || !query_.collect()) return;
        const bool vendorLoad = nvml_.active();

        if ((!g_.loadOk || !vendorLoad) && engineOk_) {
            double total3d = 0.0, totalAll = 0.0;
            bool got3d = false, gotAny = false;
            for (const auto& it : PdhQuery::items(engine_)) {
                if (!str::containsNoCase(it.name, g_.luidStr) || it.value < 0.0) continue;
                totalAll += it.value; gotAny = true;
                if (str::containsNoCase(it.name, L"engtype_3D")) { total3d += it.value; got3d = true; }
            }
            if (got3d || gotAny) {
                g_.load = std::min(got3d ? total3d : totalAll, 100.0);
                g_.loadOk = true;
            }
        }

        if ((!g_.usedOk || !vendorLoad) && memoryOk_) {
            double used = 0.0;
            bool got = false;
            for (const auto& it : PdhQuery::items(memory_)) {
                if (!str::containsNoCase(it.name, g_.luidStr) || it.value < 0.0) continue;
                used += it.value; got = true;
            }
            if (got) {
                if (g_.vram > 0 && used > static_cast<double>(g_.vram)) used = static_cast<double>(g_.vram);
                g_.vramUsed = static_cast<UINT64>(used);
                g_.vramFree = g_.vram > g_.vramUsed ? g_.vram - g_.vramUsed : 0;
                g_.usedOk = true;
            }
        }
        if (g_.usedOk && g_.vram > 0 && !g_.memLoadOk) {
            g_.memLoad = 100.0 * static_cast<double>(g_.vramUsed) / static_cast<double>(g_.vram);
            g_.memLoadOk = true;
        }
    }

    GpuStats g_;
    NvmlBackend nvml_;
    AdlBackend  adl_;
    PdhQuery    query_;
    PDH_HCOUNTER engine_ = nullptr, memory_ = nullptr;
    bool engineOk_ = false, memoryOk_ = false;
};

}  // namespace ct
