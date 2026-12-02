#include "SystemCleaner.h"
#include "StringUtil.h"
#include <shellapi.h>
#include <tlhelp32.h>

namespace coretemp {

SystemCleaner::SystemCleaner() : report_(), mutex_(), busy_(false), finished_(Job::None), worker_() {}

SystemCleaner::~SystemCleaner()
{
    if (worker_.joinable()) worker_.join();   // never leave a running thread behind
}

bool SystemCleaner::start(Job job)
{
    if (busy_.exchange(true)) return false;   // a job is already running
    if (worker_.joinable()) worker_.join();   // the previous job has finished: reclaim its thread
    // Vereiste 49: 49. useful usage of a lambda function
    // De code die de werkerthread moet uitvoeren (scan of clean, daarna 'klaar' melden) wordt als
    // lambda doorgegeven die this en de job vastlegt. Ze wordt maar één keer gebruikt, dus blijft
    // een lambda precies op de plaats waar de thread start in plaats van in een aparte functie.
    worker_ = std::thread([this, job]() {
        if (job == Job::Scan) scanNow(); else cleanNow();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            finished_ = job;
        }
        busy_.store(false);
    });
    return true;
}

bool SystemCleaner::takeFinished(Job& job)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (finished_ == Job::None) return false;
    job = finished_;
    finished_ = Job::None;
    return true;
}

SystemCleaner::Report SystemCleaner::report() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return report_;
}

void SystemCleaner::scanNow()
{
    Report r;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        r = report_;
    }
    r.files = 0;
    r.userTemp    = scanFolder(userTempDir(), false, &r.files);
    r.windowsTemp = scanFolder(windowsDir() + L"\\Temp", false, &r.files);
    r.prefetch    = scanFolder(windowsDir() + L"\\Prefetch", false, &r.files);
    r.recycle = 0;
    SHQUERYRBINFO rb{};
    rb.cbSize = sizeof rb;
    if (SHQueryRecycleBinW(nullptr, &rb) == S_OK) {
        r.recycle = static_cast<UINT64>(rb.i64Size);
        r.files += static_cast<UINT64>(rb.i64NumItems);
    }
    r.scanned = r.userTemp + r.windowsTemp + r.prefetch + r.recycle;
    std::lock_guard<std::mutex> lock(mutex_);
    report_ = r;
}

void SystemCleaner::cleanNow()
{
    UINT64 removed = 0;
    UINT64 bytes = scanFolder(userTempDir(), true, &removed)
                 + scanFolder(windowsDir() + L"\\Temp", true, &removed)
                 + scanFolder(windowsDir() + L"\\Prefetch", true, &removed);
    SHQUERYRBINFO rb{};
    rb.cbSize = sizeof rb;
    UINT64 recycleBytes = 0;
    if (SHQueryRecycleBinW(nullptr, &rb) == S_OK) recycleBytes = static_cast<UINT64>(rb.i64Size);
    if (SHEmptyRecycleBinW(nullptr, nullptr, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND) == S_OK)
        bytes += recycleBytes;
    std::lock_guard<std::mutex> lock(mutex_);
    report_.freed += bytes;
    report_.scanned = report_.userTemp = report_.windowsTemp = report_.prefetch = report_.recycle = report_.files = 0;
}

std::wstring SystemCleaner::userTempDir()
{
    wchar_t buf[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, buf);
    std::wstring p(buf, n);
    if (!p.empty() && p.back() == L'\\') p.pop_back();
    return p;
}

std::wstring SystemCleaner::windowsDir()
{
    wchar_t buf[MAX_PATH];
    UINT n = GetWindowsDirectoryW(buf, MAX_PATH);
    return n ? std::wstring(buf, n) : std::wstring(L"C:\\Windows");
}

DWORD SystemCleaner::trimWorkingSets()
{
    DWORD count = 0;
    auto snap = makeHandle(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof pe;
    if (Process32FirstW(snap.get(), &pe)) {
        do {
            auto proc = makeHandle(OpenProcess(PROCESS_SET_QUOTA | PROCESS_QUERY_INFORMATION, FALSE, pe.th32ProcessID));
            if (proc && SetProcessWorkingSetSize(proc.get(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1))) ++count;
        } while (Process32NextW(snap.get(), &pe));
    }
    return count;
}

bool SystemCleaner::flushDns()
{
    Library dns;
    if (!dns.load(L"dnsapi.dll")) return false;
    auto flush = dns.proc<BOOL (WINAPI*)(void)>("DnsFlushResolverCache");
    return flush && flush();
}

UINT64 SystemCleaner::scanFolder(const std::wstring& dir, bool deleteFiles, UINT64* fileCount)
{
    WIN32_FIND_DATAW fd;
    HANDLE find = FindFirstFileW((dir + L"\\*.*").c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) return 0;
    UINT64 total = 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring full = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                total += scanFolder(full, deleteFiles, fileCount);
            if (deleteFiles) RemoveDirectoryW(full.c_str());
        } else {
            total += (static_cast<UINT64>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
            if (fileCount) ++*fileCount;
            if (deleteFiles) {
                SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(full.c_str());
            }
        }
    } while (FindNextFileW(find, &fd));
    FindClose(find);
    return total;
}

}  // namespace coretemp
