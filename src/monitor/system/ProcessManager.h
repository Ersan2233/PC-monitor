#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// ProcessManager.h - Process list (top memory users) with end/boost actions.

#include "core/Platform.h"
#include "core/Win32Handles.h"

namespace ct {

/* ======================================================================
 *  Process list (top memory users)
 * ====================================================================== */
struct ProcessRow {
    DWORD        pid = 0, threads = 0;
    SIZE_T       memory = 0;
    std::wstring name;
};

class ProcessManager {
public:
    static std::vector<ProcessRow> topByMemory(size_t count)
    {
        std::vector<ProcessRow> all;
        auto snap = makeHandle(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        if (!snap) return all;
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof pe;
        if (Process32FirstW(snap.get(), &pe)) {
            do {
                if (pe.th32ProcessID <= 4) continue;
                ProcessRow row;
                row.pid = pe.th32ProcessID;
                row.threads = pe.cntThreads;
                row.name = pe.szExeFile;
                auto proc = makeHandle(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID));
                if (proc) {
                    PROCESS_MEMORY_COUNTERS pmc{};
                    pmc.cb = sizeof pmc;
                    if (GetProcessMemoryInfo(proc.get(), &pmc, sizeof pmc)) row.memory = pmc.WorkingSetSize;
                }
                all.push_back(std::move(row));
            } while (Process32NextW(snap.get(), &pe));
        }
        count = std::min(count, all.size());
        std::partial_sort(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(count), all.end(),
                          [](const ProcessRow& a, const ProcessRow& b) { return a.memory > b.memory; });
        all.resize(count);
        return all;
    }

    static void terminate(DWORD pid)
    {
        auto h = makeHandle(OpenProcess(PROCESS_TERMINATE, FALSE, pid));
        if (h) TerminateProcess(h.get(), 0);
    }

    static void boost(DWORD pid)
    {
        auto h = makeHandle(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid));
        if (h) SetPriorityClass(h.get(), HIGH_PRIORITY_CLASS);
    }
};

}  // namespace ct
