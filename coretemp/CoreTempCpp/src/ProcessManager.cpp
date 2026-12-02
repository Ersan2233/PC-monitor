#include "ProcessManager.h"
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>

namespace coretemp {

// Vereiste 21: 21. at least 2 default constructors
// Standaardconstructor: een leeg ProcessInfo-object (pid 0, geen naam) waarmee je een vector kan
// vullen of dat je later invult.
ProcessInfo::ProcessInfo() : pid_(0), threads_(0), memory_(0), name_() {}

// Vereiste 22: 22. at least 2 parameterized constructors
// Geparametriseerde constructor: maakt in één keer een volledig ingevuld ProcessInfo-object van
// pid, naam, aantal threads en geheugengebruik.
// Vereiste 43: 43. 2 useful (modern) call-by-references
// De std::wstring name wordt per waarde meegegeven en daarna VERPLAATST (std::move) in het lid
// (rvalue/move-semantiek): een tijdelijke string wordt niet gekopieerd. Andere plaatsen gebruiken
// const& (helemaal geen kopie).
ProcessInfo::ProcessInfo(DWORD pid, std::wstring name, DWORD threads, SIZE_T memory)
    : pid_(pid), threads_(threads), memory_(memory), name_(std::move(name))
{
}

// Vereiste 23: 23. at least 2 copy constructors
// Kopieerconstructor: ProcessInfo-objecten worden in een vector bewaard en gesorteerd; elke kopie
// krijgt een eigen naamstring.
ProcessInfo::ProcessInfo(const ProcessInfo& other)
    : pid_(other.pid_), threads_(other.threads_), memory_(other.memory_), name_(other.name_)
{
}

std::vector<ProcessInfo> ProcessManager::topByMemory(size_t count)
{
    std::vector<ProcessInfo> all;
    auto snap = makeHandle(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap) return all;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof pe;
    if (Process32FirstW(snap.get(), &pe)) {
        do {
            if (pe.th32ProcessID <= 4) continue;
            ProcessInfo row(pe.th32ProcessID, pe.szExeFile, pe.cntThreads, 0);
            auto proc = makeHandle(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID));
            if (proc) {
                PROCESS_MEMORY_COUNTERS pmc{};
                pmc.cb = sizeof pmc;
                if (GetProcessMemoryInfo(proc.get(), &pmc, sizeof pmc)) row.setMemory(pmc.WorkingSetSize);
            }
            all.push_back(std::move(row));
        } while (Process32NextW(snap.get(), &pe));
    }
    count = std::min(count, all.size());
    // Vereiste 49: 49. useful usage of a lambda function
    // De sorteervolgorde ('meeste geheugen eerst') is enkel hier nodig en is daarom een kleine
    // lambda rechtstreeks bij de aanroep van std::partial_sort in plaats van een aparte functie.
    std::partial_sort(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(count), all.end(),
                      [](const ProcessInfo& a, const ProcessInfo& b) { return a.memory() > b.memory(); });
    all.resize(count);
    return all;
}

void ProcessManager::terminate(DWORD pid)
{
    auto h = makeHandle(OpenProcess(PROCESS_TERMINATE, FALSE, pid));
    if (h) TerminateProcess(h.get(), 0);
}

void ProcessManager::boost(DWORD pid)
{
    auto h = makeHandle(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid));
    if (h) SetPriorityClass(h.get(), HIGH_PRIORITY_CLASS);
}

}  // namespace coretemp
