// StringUtil.h - string helpers (std::wstring based) in namespace coretemp::str
#ifndef CORETEMP_STRINGUTIL_H
#define CORETEMP_STRINGUTIL_H

#include "Platform.h"

#include <cwchar>
#include <string>

namespace coretemp {
// Vereiste 44: 44. useful string class usage (c++ functionality)
// Alle tekst is std::wstring (nooit char-arrays met strcpy): automatisch geheugenbeheer, geen
// bufferoverflows, +, ==, find() en substr(). format() bouwt een std::wstring uit printf-achtige
// tekst en zet std::wstring-argumenten zelf om naar c_str(), zodat beide stijlen veilig gemengd
// kunnen worden.
namespace str {

/* std::wstring arguments are converted to c_str() so they are safe in printf-style calls */
template <typename T>
inline const T& arg(const T& v) { return v; }
inline const wchar_t* arg(const std::wstring& s) { return s.c_str(); }

/* printf-style formatting that returns a std::wstring */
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

std::wstring widen(const char* s, UINT codePage = CP_ACP);   // narrow -> wide
std::string  narrow(const std::wstring& s);                  // wide -> UTF-8
std::wstring lower(std::wstring s);
bool         containsNoCase(const std::wstring& haystack, const std::wstring& needle);
std::wstring formatRate(double bytesPerSecond);
std::wstring formatBytes(double bytes);

}  // namespace str
}  // namespace coretemp

#endif  // CORETEMP_STRINGUTIL_H
