#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// SystemCleaner.h - Cleaner & optimizer tools (junk files, recycle bin, working sets, DNS).

#include "core/Platform.h"
#include "core/StringUtils.h"
#include "core/Win32Handles.h"

namespace ct {

/* ======================================================================
 *  Cleaner & optimizer tools
 * ====================================================================== */
class SystemCleaner {
public:
    struct Report {
        UINT64 scanned = 0, freed = 0;
        UINT64 userTemp = 0, windowsTemp = 0, prefetch = 0, recycle = 0;
        UINT64 files = 0;
    };

    void scan()
    {
        r_.files = 0;
        r_.userTemp    = scanFolder(userTempDir(), false, &r_.files);
        r_.windowsTemp = scanFolder(windowsDir() + L"\\Temp", false, &r_.files);
        r_.prefetch    = scanFolder(windowsDir() + L"\\Prefetch", false, &r_.files);
        r_.recycle = 0;
        SHQUERYRBINFO rb{};
        rb.cbSize = sizeof rb;
        if (SHQueryRecycleBinW(nullptr, &rb) == S_OK) {
            r_.recycle = static_cast<UINT64>(rb.i64Size);
            r_.files += static_cast<UINT64>(rb.i64NumItems);
        }
        r_.scanned = r_.userTemp + r_.windowsTemp + r_.prefetch + r_.recycle;
    }

    void clean()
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
        r_.freed += bytes;
        r_.scanned = r_.userTemp = r_.windowsTemp = r_.prefetch = r_.recycle = r_.files = 0;
    }

    const Report& report() const { return r_; }

    /* empties the working set of every process we may open; returns the count */
    static DWORD trimWorkingSets()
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

    static bool flushDns()
    {
        Library dns;
        if (!dns.load(L"dnsapi.dll")) return false;
        auto flush = dns.proc<BOOL (WINAPI*)(void)>("DnsFlushResolverCache");
        return flush && flush();
    }

private:
    static std::wstring userTempDir()
    {
        wchar_t buf[MAX_PATH];
        DWORD n = GetTempPathW(MAX_PATH, buf);
        std::wstring p(buf, n);
        if (!p.empty() && p.back() == L'\\') p.pop_back();
        return p;
    }

    static std::wstring windowsDir()
    {
        wchar_t buf[MAX_PATH];
        UINT n = GetWindowsDirectoryW(buf, MAX_PATH);
        return n ? std::wstring(buf, n) : std::wstring(L"C:\\Windows");
    }

    /* sums (and optionally deletes) everything below dir.
     * Reparse points (junctions / symlinks) are never followed. */
    static UINT64 scanFolder(const std::wstring& dir, bool deleteFiles, UINT64* fileCount)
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

    Report r_;
};

}  // namespace ct
