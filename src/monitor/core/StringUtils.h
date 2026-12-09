#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// StringUtils.h - String helpers (printf-style wstring formatting, widening, case-insensitive search).

#include "core/Platform.h"

namespace ct {

namespace str {

// Small string helpers are inline because they are tiny utility operations used throughout this translation unit.
// Vereiste 34: useful template function or class
// arg<T> preserves the type of format arguments; format() reuses that template for multiple argument types.
// Vereiste 44: useful string class usage (c++ functionality)
// std::wstring/std::string carry hardware names and Windows API text without fixed-size buffers.
template <typename T> inline const T& arg(const T& v) { return v; }
inline const wchar_t* arg(const std::wstring& s) { return s.c_str(); }

/* printf-style formatting that returns a std::wstring.
 * std::wstring arguments are converted to c_str() automatically. */
template <typename... Args>
std::wstring format(const wchar_t* fmt, const Args&... args)
{
    wchar_t buf[512];
    if constexpr (sizeof...(Args) == 0) {
        std::wcsncpy(buf, fmt, 511);
    } else {
        _snwprintf(buf, 511, fmt, arg(args)...);
    }
    buf[511] = 0;
    return buf;
}

inline std::wstring widen(const char* s, UINT codePage = CP_ACP)
{
    if (!s || !*s) return {};
    int n = MultiByteToWideChar(codePage, 0, s, -1, nullptr, 0);
    if (n <= 1) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(codePage, 0, s, -1, &w[0], n);
    w.resize(static_cast<size_t>(n) - 1);
    return w;
}

inline std::wstring lower(std::wstring s)
{
    for (auto& c : s) if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c + 32);
    return s;
}

inline bool containsNoCase(const std::wstring& haystack, const std::wstring& needle)
{
    if (needle.empty()) return false;
    return lower(haystack).find(lower(needle)) != std::wstring::npos;
}

inline std::wstring formatRate(double bps)
{
    if (bps >= 1048576.0) return format(L"%.1f MB/s", bps / 1048576.0);
    if (bps >= 1024.0)    return format(L"%.0f KB/s", bps / 1024.0);
    return format(L"%.0f B/s", bps);
}

inline std::wstring formatBytes(double b)
{
    if (b >= 1073741824.0) return format(L"%.2f GB", b / 1073741824.0);
    if (b >= 1048576.0)    return format(L"%.1f MB", b / 1048576.0);
    if (b >= 1024.0)       return format(L"%.0f KB", b / 1024.0);
    return format(L"%.0f B", b);
}

}  // namespace str

}  // namespace ct
