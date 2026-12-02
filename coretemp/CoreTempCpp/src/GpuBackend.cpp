#include "GpuBackend.h"
#include <algorithm>
#include <cstdlib>

namespace coretemp {

bool NvmlBackend::init(GpuStats& g)
{
    if (g.vendorId != 0x10DE) return false;
    for (const wchar_t* p : { L"nvml.dll",
                              L"C:\\Windows\\System32\\nvml.dll",
                              L"C:\\Program Files\\NVIDIA Corporation\\NVSMI\\nvml.dll",
                              L"C:\\Program Files (x86)\\NVIDIA Corporation\\NVSMI\\nvml.dll" })
        if (lib_.load(p)) break;
    if (!lib_) return false;

    auto fnInit   = lib_.proc<FnVoid>("nvmlInit_v2");
    fnShutdown_   = lib_.proc<FnVoid>("nvmlShutdown");
    auto fnCount  = lib_.proc<FnCount>("nvmlDeviceGetCount_v2");
    auto fnHandle = lib_.proc<FnHandle>("nvmlDeviceGetHandleByIndex_v2");
    auto fnName   = lib_.proc<FnName>("nvmlDeviceGetName");
    auto fnDriver = lib_.proc<FnDriver>("nvmlSystemGetDriverVersion");
    temp_       = lib_.proc<FnUint>("nvmlDeviceGetTemperature");
    tempV_      = lib_.proc<FnTempV>("nvmlDeviceGetTemperatureV");
    clock_      = lib_.proc<FnUint>("nvmlDeviceGetClockInfo");
    threshold_  = lib_.proc<FnUint>("nvmlDeviceGetTemperatureThreshold");
    power_      = lib_.proc<FnU>("nvmlDeviceGetPowerUsage");
    fan_        = lib_.proc<FnU>("nvmlDeviceGetFanSpeed");
    util_       = lib_.proc<FnUtil>("nvmlDeviceGetUtilizationRates");
    mem_        = lib_.proc<FnMem>("nvmlDeviceGetMemoryInfo");
    pcieGen_    = lib_.proc<FnU>("nvmlDeviceGetCurrPcieLinkGeneration");
    pcieWidth_  = lib_.proc<FnU>("nvmlDeviceGetCurrPcieLinkWidth");
    pcieTput_   = lib_.proc<FnUint>("nvmlDeviceGetPcieThroughput");
    powerLimit_ = lib_.proc<FnU>("nvmlDeviceGetPowerManagementLimit");

    if (!fnInit || !fnHandle || (!tempV_ && !temp_)) { lib_.reset(); return false; }
    if (fnInit() != 0) { lib_.reset(); return false; }
    initialized_ = true;

    /* several NVIDIA cards: pick the one that matches the DXGI adapter name */
    unsigned count = 0;
    if (fnCount && fnName && fnCount(&count) == 0 && count > 1) {
        for (unsigned i = 0; i < count && !device_; ++i) {
            void* h = nullptr;
            char nm[96] = {};
            if (fnHandle(i, &h) == 0 && h && fnName(h, nm, sizeof nm) == 0) {
                std::wstring w = str::widen(nm);
                if (str::containsNoCase(g.name, w) || str::containsNoCase(w, g.name)) device_ = h;
            }
        }
    }
    if (!device_ && (fnHandle(0, &device_) != 0 || !device_)) { shutdown(); return false; }

    char buf[96] = {};
    if (fnName && fnName(device_, buf, sizeof buf) == 0) g.name = str::widen(buf);
    if (fnDriver && fnDriver(buf, sizeof buf) == 0) g.driver = str::widen(buf);
    g.tlimit = 0;   // only shown when the driver reports one
    unsigned thr = 0;
    if (threshold_ && threshold_(device_, 1, &thr) == 0 && thr > 0) g.tlimit = static_cast<int>(thr);
    return true;
}

void NvmlBackend::sample(GpuStats& g)
{
    if (!device_) return;
    g.clearReadings();
    unsigned v = 0;

    if (tempV_) {
        TempV1 t{};
        t.version = kTempV1Version;
        t.sensorType = 0;   // NVML_TEMPERATURE_GPU
        if (tempV_(device_, &t) == 0 && t.temperature > 0 && t.temperature < 150) {
            g.temp = t.temperature;
            g.tempOk = true;
        }
    }
    /* older drivers only expose the legacy symbol */
    if (!g.tempOk && temp_ && temp_(device_, 0, &v) == 0 && v > 0 && v < 150) {
        g.temp = v;
        g.tempOk = true;
    }
    g.trackTemperature();

    if (clock_ && clock_(device_, 0, &v) == 0) { g.coreOk = true; g.coreMhz = v; }
    if (clock_ && clock_(device_, 2, &v) == 0) { g.memOk = true;  g.memMhz = v; }
    if (power_ && power_(device_, &v) == 0)    { g.powerOk = true; g.power = v / 1000.0; }
    if (fan_ && fan_(device_, &v) == 0)        { g.fanOk = true;  g.fan = v; }

    Util u{};
    if (util_ && util_(device_, &u) == 0) {
        g.loadOk = true; g.load = u.gpu;
        g.memLoadOk = true; g.memLoad = u.memory;
    }
    Mem m{};
    if (mem_ && mem_(device_, &m) == 0) {
        g.usedOk = true;
        g.vramUsed = m.used;
        g.vramFree = m.free;
        if (m.total) g.vram = m.total;
    }
    if (powerLimit_ && powerLimit_(device_, &v) == 0) { g.powerLimitOk = true; g.powerLimit = v / 1000.0; }

    unsigned gen = 0, width = 0;
    if (pcieGen_ && pcieWidth_ && pcieGen_(device_, &gen) == 0 && pcieWidth_(device_, &width) == 0) {
        g.pcieGen = static_cast<std::uint8_t>(gen);
        g.pcieWidth = static_cast<std::uint8_t>(width);
        g.pcieOk = true;
    }
    if (pcieTput_) {
        unsigned tx = 0, rx = 0;
        bool txOk = pcieTput_(device_, 0, &tx) == 0;
        bool rxOk = pcieTput_(device_, 1, &rx) == 0;
        g.pcieRateOk = txOk || rxOk;
        if (g.pcieRateOk) { g.pcieTx = tx; g.pcieRx = rx; }
    }
}

void NvmlBackend::shutdown()
{
    if (initialized_ && fnShutdown_) fnShutdown_();
    initialized_ = false;
    device_ = nullptr;
    lib_.reset();
}

bool AdlBackend::init(GpuStats& g)
{
    if (g.vendorId != 0x1002) return false;
    if (!lib_.load(L"atiadlxx.dll") && !lib_.load(L"atiadlxy.dll")) return false;

    auto create   = lib_.proc<CreateFn>("ADL_Main_Control_Create");
    destroy_      = lib_.proc<DestroyFn>("ADL_Main_Control_Destroy");
    auto count    = lib_.proc<CountFn>("ADL_Adapter_NumberOfAdapters_Get");
    auto infoGet  = lib_.proc<InfoFn>("ADL_Adapter_AdapterInfo_Get");
    temperature_  = lib_.proc<TempFn>("ADL_Overdrive5_Temperature_Get");
    activity_     = lib_.proc<ActivityFn>("ADL_Overdrive5_CurrentActivity_Get");
    fan_          = lib_.proc<FanFn>("ADL_Overdrive5_FanSpeed_Get");
    if (!create || !destroy_ || !count || !infoGet || (!temperature_ && !activity_)) { lib_.reset(); return false; }
    if (create(&AdlBackend::allocate, 1) != 0) { lib_.reset(); return false; }
    created_ = true;

    int n = 0;
    if (count(&n) != 0 || n <= 0) { shutdown(); return false; }
    std::vector<AdapterInfo> infos(static_cast<size_t>(n));
    if (infoGet(infos.data(), n * static_cast<int>(sizeof(AdapterInfo))) != 0) { shutdown(); return false; }

    int best = -1;
    for (const auto& a : infos) {
        if (a.vendorId != 0x1002 || !a.present) continue;
        if (best < 0) best = a.index;
        if (str::containsNoCase(g.name, str::widen(a.name))) { best = a.index; break; }
    }
    if (best < 0) { shutdown(); return false; }
    adapter_ = best;

    /* only keep the backend when the card answers at least one query */
    Temperature t{ static_cast<int>(sizeof(Temperature)), 0 };
    Activity a{}; a.size = static_cast<int>(sizeof(Activity));
    bool works = (temperature_ && temperature_(adapter_, 0, &t) == 0) ||
                 (activity_ && activity_(adapter_, &a) == 0);
    if (!works) { shutdown(); return false; }
    return true;
}

void AdlBackend::sample(GpuStats& g)
{
    if (adapter_ < 0) return;
    g.clearReadings();

    Temperature t{ static_cast<int>(sizeof(Temperature)), 0 };
    if (temperature_ && temperature_(adapter_, 0, &t) == 0 && t.milliDegrees > 0) {
        g.temp = t.milliDegrees / 1000.0;
        if (g.temp > 0 && g.temp < 150) g.tempOk = true;
    }
    g.trackTemperature();

    Activity a{}; a.size = static_cast<int>(sizeof(Activity));
    if (activity_ && activity_(adapter_, &a) == 0) {
        if (a.engineClock > 0) { g.coreOk = true; g.coreMhz = a.engineClock / 100.0; }   // 10 kHz units
        if (a.memoryClock > 0) { g.memOk = true;  g.memMhz = a.memoryClock / 100.0; }
        if (a.activityPercent >= 0 && a.activityPercent <= 100) { g.loadOk = true; g.load = a.activityPercent; }
        if (a.currentBusLanes > 0) { g.pcieOk = true; g.pcieWidth = static_cast<std::uint8_t>(a.currentBusLanes); g.pcieGen = 0; }
    }
    FanSpeed f{ static_cast<int>(sizeof(FanSpeed)), 1 /* percent */, 0, 0 };
    if (fan_ && fan_(adapter_, 0, &f) == 0 && f.speed >= 0 && f.speed <= 100) { g.fanOk = true; g.fan = f.speed; }
}

void AdlBackend::shutdown()
{
    if (created_ && destroy_) destroy_();
    created_ = false;
    adapter_ = -1;
    lib_.reset();
}

std::unique_ptr<GpuBackend> GpuBackend::create(GpuStats& g)
{
    auto nvidia = std::make_unique<NvmlBackend>();
    if (nvidia->init(g)) return nvidia;
    auto amd = std::make_unique<AdlBackend>();
    if (amd->init(g)) return amd;
    return nullptr;   // Intel / unknown GPU or vendor library missing: only Windows counters are used
}

GpuBackend::~GpuBackend() {}

}  // namespace coretemp
