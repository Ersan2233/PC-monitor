#ifndef CORETEMP_SYSTEMCLEANER_H
#define CORETEMP_SYSTEMCLEANER_H

#include "Platform.h"
#include "WinUtil.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace coretemp {

class SystemCleaner {
public:
    struct Report {
        UINT64 scanned = 0, freed = 0;
        UINT64 userTemp = 0, windowsTemp = 0, prefetch = 0, recycle = 0;
        UINT64 files = 0;
    };
    enum class Job { None, Scan, Clean };

    SystemCleaner();
    SystemCleaner(const SystemCleaner&) = delete;    // owns a running thread
    SystemCleaner& operator=(const SystemCleaner&) = delete;
    ~SystemCleaner();

    // Vereiste 50: 50. useful usage of threads
    // Duizenden bestanden scannen en verwijderen kan seconden duren. Op de GUI-thread zou het
    // venster blokkeren ('reageert niet'). startScan() en startClean() draaien de taak op een
    // aparte std::thread; de GUI blijft tekenen en vraagt busy() en takeFinished() op met haar
    // timer. Een std::mutex beschermt het rapport dat beide threads gebruiken, een std::atomic
    // bewaart de bezig-vlag.
    bool startScan()  { return start(Job::Scan); }
    bool startClean() { return start(Job::Clean); }
    bool busy() const { return busy_.load(); }
    bool takeFinished(Job& job);          // true exactly once for every finished job
    Report report() const;                // thread-safe copy of the current numbers

    void scanNow();                       // synchronous versions (also used by the unit tests)
    void cleanNow();

    /* empties the working set of every process we may open; returns the count */
    static DWORD trimWorkingSets();

    static bool flushDns();

    /* sums (and optionally deletes) everything below dir. Reparse points are never followed. */
    static UINT64 scanFolder(const std::wstring& dir, bool deleteFiles, UINT64* fileCount);

    static std::wstring userTempDir();
    static std::wstring windowsDir();

private:
    bool start(Job job);

    Report                  report_;
    mutable std::mutex      mutex_;
    // Vereiste 31: 31. useful member variabel
    // busy_ vertelt de GUI-thread of de werkerthread nog bezig is. Hij is atomic omdat twee threads
    // hem tegelijk lezen en schrijven (voor één vlag is geen mutex nodig).
    std::atomic<bool>       busy_;
    Job                     finished_;
    std::thread             worker_;
};

}  // namespace coretemp

#endif  // CORETEMP_SYSTEMCLEANER_H
