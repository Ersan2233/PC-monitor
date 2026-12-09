// MainWindow_Sampling.cpp - MainWindow: periodic tick, sampling worker thread, telemetry publishing and CSV logging.

#include "core/Platform.h"
#include "ui/MainWindow.h"

namespace ct {

/* ======================================================================
 *  MainWindow: periodic updates
 * ====================================================================== */
void MainWindow::tick()
{
    // Never run hardware/driver queries in the GUI message loop. If a sample
    // is still in progress, skip this timer pulse rather than queueing work.
    if (samplingThreadStarted_) {
        if (!samplePending_.exchange(true, std::memory_order_acq_rel)) {
            if (!SetEvent(sampleRequestEvent_))
                samplePending_.store(false, std::memory_order_release);
        }
        return;
    }

    // Defensive fallback for systems where the sampling worker could not start.
    sampleSynchronously();
}

bool MainWindow::startSamplingThread()
{
    sampleRequestEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    sampleCompleteEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    sampleStopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!sampleRequestEvent_ || !sampleCompleteEvent_ || !sampleStopEvent_) {
        stopSamplingThread();
        return false;
    }

    samplingIntervalMs_.store(settings_.refreshMs(), std::memory_order_relaxed);
    sampleTargetHwnd_ = hwnd_;
    try {
        sampleThread_ = std::thread([this]() { samplingLoop(); });
        samplingThreadStarted_ = true;
        return true;
    } catch (...) {
        stopSamplingThread();
        return false;
    }
}

void MainWindow::stopSamplingThread() noexcept
{
    if (sampleStopEvent_) SetEvent(sampleStopEvent_);
    if (sampleRequestEvent_) SetEvent(sampleRequestEvent_);
    if (sampleCompleteEvent_) SetEvent(sampleCompleteEvent_);
    if (sampleThread_.joinable()) sampleThread_.join();
    samplingThreadStarted_ = false;
    samplePending_.store(false, std::memory_order_release);

    if (sampleRequestEvent_) { CloseHandle(sampleRequestEvent_); sampleRequestEvent_ = nullptr; }
    if (sampleCompleteEvent_) { CloseHandle(sampleCompleteEvent_); sampleCompleteEvent_ = nullptr; }
    if (sampleStopEvent_) { CloseHandle(sampleStopEvent_); sampleStopEvent_ = nullptr; }
}

void MainWindow::samplingLoop() noexcept
{
    // Sensor I/O is background work; keep it below normal priority so Windows
    // can prioritize window movement, input, and painting.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

    const HANDLE requestWaits[] = { sampleStopEvent_, sampleRequestEvent_ };
    const HANDLE completionWaits[] = { sampleStopEvent_, sampleCompleteEvent_ };
    int driveTemperatureCounter = 0;
    ULONGLONG previousSampleAtMs = GetTickCount64();

    for (;;) {
        const DWORD request = WaitForMultipleObjects(2, requestWaits, FALSE, INFINITE);
        if (request == WAIT_OBJECT_0 || request == WAIT_FAILED) break;
        if (request != WAIT_OBJECT_0 + 1) continue;

        // Reset requests are serialized with sampling to avoid races with the UI.
        if (resetRequested_.exchange(false, std::memory_order_acq_rel)) {
            cpu_.resetMinMax();
            gpu_.resetMinMax();
            system_.resetNetworkTotals();
        }

        try {
            cpu_.sample();
            gpu_.sample();
            const ULONGLONG sampleAtMs = GetTickCount64();
            const ULONGLONG elapsedMs = sampleAtMs >= previousSampleAtMs ? sampleAtMs - previousSampleAtMs : 100;
            const int interval = static_cast<int>(std::clamp<ULONGLONG>(elapsedMs, 100, 10000));
            system_.sample(interval);
            storage_.sampleVolumes();
            if ((driveTemperatureCounter++ % 3) == 0) storage_.sampleDriveTemps();
            previousSampleAtMs = GetTickCount64();
        } catch (...) {
            // A sensor/backend failure must not terminate the monitor's UI thread.
        }

        if (!sampleTargetHwnd_ || !PostMessageW(sampleTargetHwnd_, WM_APP_SAMPLES_READY, 0, 0)) break;

        // Do not start the next sample until the UI has consumed this snapshot.
        // This establishes a clear hand-off and prevents data races with widgets.
        const DWORD completion = WaitForMultipleObjects(2, completionWaits, FALSE, INFINITE);
        if (completion == WAIT_OBJECT_0 || completion == WAIT_FAILED) break;
    }
}

void MainWindow::onSamplesReady()
{
    updateCpu();
    updateGpu();
    updateMemory();
    updateStorage();
    if (renderer_.page() == Page::Proc && tick_ % 2 == 0) updateProcesses();
    ++tick_;
    publishTelemetry();

    samplePending_.store(false, std::memory_order_release);
    if (sampleCompleteEvent_) SetEvent(sampleCompleteEvent_);
}

void MainWindow::sampleSynchronously()
{
    cpu_.sample();
    gpu_.sample();
    system_.sample(settings_.refreshMs());
    storage_.sampleVolumes();
    if (tick_ % 3 == 0) storage_.sampleDriveTemps();
    if (renderer_.page() == Page::Proc && tick_ % 2 == 0) updateProcesses();
    ++tick_;
    updateCpu();
    updateGpu();
    updateMemory();
    updateStorage();
    publishTelemetry();
}

// Vereiste 60: a nice extra that you think that should deserve grading (stuff you put time in and is not rewarded by an item above)
// The live 3D component inspector and asynchronous CSV telemetry history are extra analysis features.
// Hardware polling is also isolated on a worker thread so window dragging and painting stay responsive.
// Vereiste 36: everything in one or more self-made useful namespace(s)
// Vereiste 44: useful string class usage (c++ functionality)
// This method creates one consistent snapshot from the real monitor objects.
void MainWindow::publishTelemetry()
{
    telemetry::SharedSnapshot packet{};
    packet.updatedAtMs = GetTickCount64();

    const auto copyText = [](wchar_t* destination, std::size_t capacity,
                             const std::wstring& source) {
        if (!destination || capacity == 0) return;
        std::wcsncpy(destination, source.c_str(), capacity - 1);
        destination[capacity - 1] = L'\0';
    };

    // Vereiste 38: const references bind these read-only snapshots without copying monitor data.
    // Vereiste 39: the monitor APIs and helper parameters use const T& to avoid copying strings/vectors.
    const auto& cpuIdentity = cpu_.identity();
    copyText(packet.cpuModel, std::size(packet.cpuModel), cpuIdentity.model);
    packet.cpuLoad = cpu_.totalLoad();
    packet.cpuLoadAvailable = cpu_.logicalCount() > 0 ? 1 : 0;
    if (cpu_.packagePower() > 0.0) {
        packet.cpuPower = cpu_.packagePower();
        packet.cpuPowerAvailable = 1;
    }
    for (const auto& temperature : cpu_.temps()) {
        if (temperature.ok) {
            packet.cpuTemp = temperature.now;
            packet.cpuTempAvailable = 1;
            break;
        }
    }

    const GpuStats& gpu = gpu_.stats();
    packet.gpuAvailable = gpu.found ? 1 : 0;
    copyText(packet.gpuModel, std::size(packet.gpuModel), gpu.name);
    if (gpu.tempOk) { packet.gpuTemp = gpu.temp; packet.gpuTempAvailable = 1; }
    if (gpu.loadOk) { packet.gpuLoad = gpu.load; packet.gpuLoadAvailable = 1; }
    if (gpu.powerOk) { packet.gpuPower = gpu.power; packet.gpuPowerAvailable = 1; }
    if (gpu.fanOk) { packet.gpuFanPercent = gpu.fan; packet.gpuFanAvailable = 1; }
    if (gpu.usedOk && gpu.vram > 0) {
        packet.gpuVramUsedBytes = gpu.vramUsed;
        packet.gpuVramTotalBytes = gpu.vram;
        packet.gpuVramAvailable = 1;
    }

    const SystemStats& system = system_.stats();
    packet.ramTotalBytes = static_cast<std::uint64_t>(std::max(0.0, system.ramTotal));
    packet.ramUsedBytes = static_cast<std::uint64_t>(std::max(0.0, system.ramTotal - system.ramAvail));
    if (system.ramTotal > 0.0) {
        packet.ramUsage = 100.0 * static_cast<double>(packet.ramUsedBytes) /
                          static_cast<double>(packet.ramTotalBytes);
        packet.ramAvailable = 1;
    }

    copyText(packet.motherboardModel, std::size(packet.motherboardModel), smbios_.board);
    const auto& drives = storage_.drives();
    if (!drives.empty()) {
        copyText(packet.storageModel, std::size(packet.storageModel), drives.front().model);
        if (drives.front().tempOk) {
            packet.storageTempC = drives.front().temp;
            packet.storageTempAvailable = 1;
        }
    }

    const telemetry::Sample sample(packet.cpuTemp, packet.cpuLoad,
                                   packet.gpuTemp, packet.gpuLoad,
                                   packet.ramUsage, packet.updatedAtMs,
                                   packet.cpuTempAvailable != 0, packet.cpuLoadAvailable != 0,
                                   packet.gpuTempAvailable != 0, packet.gpuLoadAvailable != 0,
                                   packet.ramAvailable != 0);
    telemetryHistory_.push(sample);
    if (telemetryLogger_ && telemetryLogger_->isRunning())
        telemetryLogger_->enqueue(sample);

    telemetryPublisher_.publish(packet);
}

// Vereiste 47: useful usage of (modern) file-I/O
// Vereiste 48: useful exception handling
void MainWindow::startTelemetryLogging()
{
    try {
        wchar_t localAppData[MAX_PATH]{};
        const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
        std::filesystem::path logDirectory = (length > 0 && length < MAX_PATH)
            ? std::filesystem::path(localAppData)
            : std::filesystem::path(exeDir_);
        logDirectory /= L"CoreTempCpp";
        std::filesystem::create_directories(logDirectory);
        const std::filesystem::path logFile = logDirectory / L"telemetry.csv";

        telemetryLogger_ = std::make_unique<telemetry::CsvLogger>(logFile.wstring());
        if (!telemetryLogger_->start()) {
            const std::string message = telemetryLogger_->lastError();
            telemetryLogger_.reset();
            const std::wstring wideMessage(message.begin(), message.end());
            MessageBoxW(hwnd_, wideMessage.c_str(), L"Telemetry logging", MB_OK | MB_ICONERROR);
            return;
        }
        const std::wstring message = L"CSV telemetry logging started.\nFile: " + logFile.wstring();
        MessageBoxW(hwnd_, message.c_str(), L"Telemetry logging", MB_OK | MB_ICONINFORMATION);
    } catch (const std::exception& ex) {
        const std::wstring message(ex.what(), ex.what() + std::strlen(ex.what()));
        MessageBoxW(hwnd_, message.c_str(), L"Telemetry logging", MB_OK | MB_ICONERROR);
    }
}

void MainWindow::stopTelemetryLogging()
{
    if (!telemetryLogger_) return;
    telemetryLogger_->stop();
    const std::string error = telemetryLogger_->lastError();
    telemetryLogger_.reset();
    if (!error.empty()) {
        const std::wstring wideError(error.begin(), error.end());
        MessageBoxW(hwnd_, wideError.c_str(), L"Telemetry logging", MB_OK | MB_ICONERROR);
    } else {
        MessageBoxW(hwnd_, L"CSV telemetry logging stopped.", L"Telemetry logging", MB_OK | MB_ICONINFORMATION);
    }
}

}  // namespace ct
