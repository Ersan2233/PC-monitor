// MainWindow_Updates.cpp - MainWindow: copies the latest sensor snapshots into the UI fields.

#include "core/Platform.h"
#include "ui/MainWindow.h"

namespace ct {

void MainWindow::updateCpu()
{
    const auto& id = cpu_.identity();
    cpuUi_.model.set(id.model);
    cpuUi_.platform.set(smbios_.platform);
    if (cpu_.vid() > 0.0) cpuUi_.vid.setf(L"%.3f V", cpu_.vid()); else cpuUi_.vid.set(L"--");
    cpuUi_.cache.set(id.cache);
    cpuUi_.revision.set(id.revision);
    cpuUi_.lithography.set(id.lithography);
    cpuUi_.cpuid.set(id.cpuid);
    if (cpu_.packagePower() > 0.0) cpuUi_.pkgPower.setf(L"%.1f W", cpu_.packagePower()); else cpuUi_.pkgPower.set(L"--");
    cpuUi_.temps.tjMax.setf(L"%d\u00B0C", cpu_.tjMax());

    for (int i = 0; i < cpu_.coreCount(); ++i) {
        double mhz, ld;
        cpu_.coreAverage(i, mhz, ld);
        const size_t k = static_cast<size_t>(i);
        if (mhz > 0) cpuUi_.freq[k].setf(L"%.2fMHz (100.00 x %.1f)", mhz, mhz / 100.0);
        else         cpuUi_.freq[k].set(L"--");
        cpuUi_.load[k].setf(L"%.0f%%", ld);
    }

    const auto& temps = cpu_.temps();
    for (size_t i = 0; i < temps.size(); ++i) {
        auto& t = cpuUi_.temps;
        if (temps[i].ok) {
            t.current[i].setf(L"%.0f\u00B0C", temps[i].now);
            t.min[i].setf(L"%.0f\u00B0C", temps[i].min);
            t.max[i].setf(L"%.0f\u00B0C", temps[i].max);
        } else {
            t.current[i].set(L"--"); t.min[i].set(L"--"); t.max[i].set(L"--");
        }
        if (i == 0 && cpu_.packagePower() > 0.0) t.power[i].setf(L"%.1f W", cpu_.packagePower());
        else t.power[i].set(L"--");
    }

    for (size_t i = 0; i < monitors_.size(); ++i) {
        cpuUi_.monName[i].set(monitors_[i].name);
        cpuUi_.monRes[i].set(monitors_[i].resolution);
        cpuUi_.monDepth[i].set(monitors_[i].depth);
        cpuUi_.monInfo[i].set(monitors_[i].info);
    }
}

void MainWindow::updateGpu()
{
    const GpuStats& g = gpu_.stats();
    auto& u = gpuUi_;
    u.name.set(g.found ? g.name : L"No GPU found");
    u.driver.set(g.driver.empty() ? L"--" : g.driver);
    if (g.pcieOk) u.vendor.setf(L"%ls (x%u)", g.vendor, g.pcieWidth);
    else          u.vendor.set(g.found ? g.vendor : L"--");
    if (g.vram) u.vram.setf(L"%.0f MB", g.vram / 1048576.0); else u.vram.set(L"--");
    if (g.coreOk) u.core.setf(L"%.0f MHz", g.coreMhz); else u.core.set(L"--");
    if (g.loadOk) u.coreLoad.setf(L"%.0f%%", g.load); else u.coreLoad.set(L"--");
    if (g.memOk)  u.mem.setf(L"%.0f MHz", g.memMhz); else u.mem.set(L"--");
    if (g.usedOk && g.vram) {
        u.memLoad.setf(L"%.0f%%", 100.0 * static_cast<double>(g.vramUsed) / static_cast<double>(g.vram));
        u.vramUse.setf(L"%.0f / %.0f MB", g.vramUsed / 1048576.0, g.vram / 1048576.0);
        u.vramFree.setf(L"%.0f MB", g.vramFree / 1048576.0);
    } else {
        u.memLoad.set(L"--"); u.vramUse.set(L"--"); u.vramFree.set(L"--");
    }
    if (g.memLoadOk) u.memLoad.setf(L"%.0f%%", g.memLoad);
    if (g.fanOk)   u.fan.setf(L"%.0f%%", g.fan);          else u.fan.set(L"--");
    if (g.powerOk) u.power.setf(L"%.1f W", g.power);      else u.power.set(L"--");
    if (g.powerLimitOk) u.powerLimit.setf(L"%.0f W", g.powerLimit); else u.powerLimit.set(L"--");
    if (g.pcieOk) {
        if (g.pcieGen) u.pcie.setf(L"Gen %u x%u", g.pcieGen, g.pcieWidth);
        else           u.pcie.setf(L"x%u", g.pcieWidth);
    } else u.pcie.set(L"--");
    if (g.pcieRateOk) u.pcieRate.setf(L"RX %.0f / TX %.0f KB/s", g.pcieRx, g.pcieTx);
    else u.pcieRate.set(L"--");

    auto& t = u.temps;
    if (g.tlimit > 0) t.tjMax.setf(L"%d\u00B0C", g.tlimit); else t.tjMax.set(L"--");
    if (g.tempOk) {
        t.current[0].setf(L"%.0f\u00B0C", g.temp);
        if (g.tmin < 1e8)  t.min[0].setf(L"%.0f\u00B0C", g.tmin); else t.min[0].set(L"--");
        if (g.tmax > -1e8) t.max[0].setf(L"%.0f\u00B0C", g.tmax); else t.max[0].set(L"--");
    } else {
        t.current[0].set(L"N/A"); t.min[0].set(L"--"); t.max[0].set(L"--");
    }
    if (g.powerOk) t.power[0].setf(L"%.1f W", g.power); else t.power[0].set(L"--");
}

void MainWindow::updateMemory()
{
    const SystemStats& s = system_.stats();
    auto& u = gpuUi_;
    constexpr double GB = 1073741824.0;
    const double used = s.ramTotal - s.ramAvail;
    u.ramType.set(smbios_.ramType);
    u.ramModules.set(smbios_.ramDesc);
    u.ramTotal.setf(L"%.1f GB", s.ramTotal / GB);
    u.ramUse.setf(L"%.1f GB", used / GB);
    u.ramUsePc.setf(L"%.0f%%", s.ramTotal > 0 ? 100.0 * used / s.ramTotal : 0.0);
    u.ramAvail.setf(L"%.1f GB", s.ramAvail / GB);
    u.ramAvailPc.setf(L"%.0f%%", s.ramTotal > 0 ? 100.0 * s.ramAvail / s.ramTotal : 0.0);
    u.ramCache.setf(L"%.1f GB", s.ramCache / GB);
    if (s.pageTotal > 0) u.ramPage.setf(L"%.1f GB", s.pageUsed / GB); else u.ramPage.set(L"--");
    u.ramCommit.setf(L"%.1f / %.1f GB", s.commitUsed / GB, s.commitLimit / GB);
    u.ramCommitPc.setf(L"%.0f%%", s.commitLimit > 0 ? 100.0 * s.commitUsed / s.commitLimit : 0.0);
    u.procs.setf(L"%lu", s.procs);
    u.threads.setf(L"%lu", s.threads);
    u.handles.setf(L"%lu", s.handles);
}

void MainWindow::updateStorage()
{
    const SystemStats& s = system_.stats();
    auto& u = storageUi_;
    constexpr double GB = 1073741824.0;
    u.computer.set(s.computer);

    const auto& vols = storage_.volumes();
    for (size_t i = 0; i < vols.size(); ++i) {
        if (vols[i].ok) {
            double used = vols[i].total - vols[i].free;
            u.vol[i].setf(L"%.1f / %.1f GB", used / GB, vols[i].total / GB);
            u.volPc[i].setf(L"%.0f%%", vols[i].total > 0 ? 100.0 * used / vols[i].total : 0.0);
        } else {
            u.vol[i].set(L"--"); u.volPc[i].set(L"--");
        }
    }
    const auto& drvs = storage_.drives();
    for (size_t i = 0; i < drvs.size(); ++i) {
        if (drvs[i].size) u.model[i].setf(L"%ls (%.0f GB)", drvs[i].model, drvs[i].size / GB);
        else              u.model[i].set(drvs[i].model);
        if (drvs[i].tempOk) u.temp[i].setf(L"%d\u00B0C", drvs[i].temp); else u.temp[i].set(L"--");
        if (drvs[i].wearOk) u.wear[i].setf(L"%d%% used", drvs[i].wear); else u.wear[i].set(L"--");
    }

    u.read.set(str::formatRate(s.diskRead));
    u.write.set(str::formatRate(s.diskWrite));
    u.active.setf(L"%.0f%%", s.diskActive);
    u.latency.setf(L"%.1f ms", s.diskLatencyMs);
    u.iopsRead.setf(L"%.0f", s.iopsRead);
    u.iopsWrite.setf(L"%.0f", s.iopsWrite);
    u.down.set(str::formatRate(s.netDown));
    u.up.set(str::formatRate(s.netUp));
    u.totalDown.set(str::formatBytes(s.netTotalDown));
    u.totalUp.set(str::formatBytes(s.netTotalUp));

    u.board.set(smbios_.board);
    u.bios.set(smbios_.bios);
    u.os.set(s.os);
    const unsigned long long up = GetTickCount64() / 1000;
    u.uptime.setf(L"%llud %02lluh %02llum %02llus", up / 86400, (up / 3600) % 24, (up / 60) % 60, up % 60);
    u.power.set(s.powerSource);
    u.battery.set(s.battery);

    const auto& r = cleaner_.report();
    cleanerUi_.scanned.set(str::formatBytes(static_cast<double>(r.scanned)));
    cleanerUi_.freed.set(str::formatBytes(static_cast<double>(r.freed)));
    cleanerUi_.userTemp.set(str::formatBytes(static_cast<double>(r.userTemp)));
    cleanerUi_.windowsTemp.set(str::formatBytes(static_cast<double>(r.windowsTemp)));
    cleanerUi_.prefetch.set(str::formatBytes(static_cast<double>(r.prefetch)));
    cleanerUi_.recycle.set(str::formatBytes(static_cast<double>(r.recycle)));
    cleanerUi_.fileCount.setf(L"%llu files", static_cast<unsigned long long>(r.files));

    optimizerUi_.cpuLoad.setf(L"%.0f%%", cpu_.totalLoad());
    optimizerUi_.ramLoad.setf(L"%.1f / %.1f GB", (s.ramTotal - s.ramAvail) / GB, s.ramTotal / GB);
    optimizerUi_.diskLoad.setf(L"%.0f%%", s.diskActive);
    optimizerUi_.netRate.setf(L"Down %ls  |  Up %ls", str::formatRate(s.netDown), str::formatRate(s.netUp));
}

void MainWindow::updateProcesses()
{
    const auto top = ProcessManager::topByMemory(PROC_ROWS);
    for (size_t i = 0; i < PROC_ROWS; ++i) {
        auto& p = processUi_;
        if (i < top.size() && top[i].pid) {
            p.pids[i] = top[i].pid;
            p.pid[i].setf(L"%lu", top[i].pid);
            p.name[i].set(top[i].name);
            p.memory[i].setf(L"%.1f MB", static_cast<double>(top[i].memory) / 1048576.0);
            p.threads[i].setf(L"%lu", top[i].threads);
        } else {
            p.pids[i] = 0;
            p.pid[i].set(L"--"); p.name[i].set(L"--"); p.memory[i].set(L"--"); p.threads[i].set(L"--");
        }
    }
}

}  // namespace ct
