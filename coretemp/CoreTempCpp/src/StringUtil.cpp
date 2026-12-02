#include "StringUtil.h"

namespace coretemp {
namespace str {

std::wstring widen(const char* s, UINT codePage)
{
    if (s == nullptr || *s == '\0') return {};
    int n = MultiByteToWideChar(codePage, 0, s, -1, nullptr, 0);
    if (n <= 1) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(codePage, 0, s, -1, &w[0], n);
    w.resize(static_cast<size_t>(n) - 1);
    return w;
}

std::string narrow(const std::wstring& s)
{
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring lower(std::wstring s)
{
    for (auto& c : s)
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c + 32);
    return s;
}

bool containsNoCase(const std::wstring& haystack, const std::wstring& needle)
{
    if (needle.empty()) return false;
    return lower(haystack).find(lower(needle)) != std::wstring::npos;
}

std::wstring formatRate(double bps)
{
    if (bps >= 1048576.0) return format(L"%.1f MB/s", bps / 1048576.0);
    if (bps >= 1024.0)    return format(L"%.0f KB/s", bps / 1024.0);
    return format(L"%.0f B/s", bps);
}

std::wstring formatBytes(double b)
{
    if (b >= 1073741824.0) return format(L"%.2f GB", b / 1073741824.0);
    if (b >= 1048576.0)    return format(L"%.1f MB", b / 1048576.0);
    if (b >= 1024.0)       return format(L"%.0f KB", b / 1024.0);
    return format(L"%.0f B", b);
}

}  // namespace str
}  // namespace coretemp
