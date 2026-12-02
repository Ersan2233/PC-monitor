#include "SmbiosInfo.h"

#include "Platform.h"
#include "StringUtil.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace coretemp {

namespace {

unsigned rd16(const BYTE* p) { unsigned short v; std::memcpy(&v, p, 2); return v; }
DWORD    rd32(const BYTE* p) { DWORD v; std::memcpy(&v, p, 4); return v; }

/* string number idx (1-based) of an SMBIOS structure that starts at t */
std::string smString(const BYTE* t, const BYTE* end, int idx)
{
    if (idx <= 0) return {};
    const char* p = reinterpret_cast<const char*>(t + t[1]);
    const char* e = reinterpret_cast<const char*>(end);
    for (int i = 1; i <= idx; ++i) {
        if (p >= e || !*p) return {};
        const char* z = std::find(p, e, '\0');
        if (i == idx) return std::string(p, z);
        p = z + 1;
    }
    return {};
}

}  // namespace

void SmbiosInfo::read()
{
    constexpr DWORD kRSMB = 0x52534D42;
    UINT size = GetSystemFirmwareTable(kRSMB, 0, nullptr, 0);
    if (!size) return;
    std::vector<BYTE> table(size);
    if (GetSystemFirmwareTable(kRSMB, 0, table.data(), size) != size || size < 8) return;

    DWORD len = rd32(table.data() + 4);
    const BYTE* t   = table.data() + 8;
    const BYTE* end = t + len;
    if (end > table.data() + size) end = table.data() + size;

    int modules = 0;
    unsigned totalMB = 0, firstMB = 0, memType = 0, memSpeed = 0;
    bool sameSize = true, gotSocket = false;

    while (t + 4 <= end) {
        const BYTE type = t[0], l = t[1];
        if (l < 4) break;
        const BYTE* s = t + l;

        if (type == 0 && l > 8) {
            bios = str::format(L"%ls  (%ls)", str::widen(smString(t, end, t[5]).c_str()),
                               str::widen(smString(t, end, t[8]).c_str()));
        } else if (type == 2 && l > 5) {
            board = str::format(L"%ls %ls", str::widen(smString(t, end, t[4]).c_str()),
                                str::widen(smString(t, end, t[5]).c_str()));
        } else if (type == 4 && l > 4 && !gotSocket) {
            std::string sock = smString(t, end, t[4]);
            if (!sock.empty()) {
                std::wstring w = str::widen(sock.c_str());
                platform = (_wcsnicmp(w.c_str(), L"socket", 6) == 0) ? w : L"Socket " + w;
                gotSocket = true;
            }
        } else if (type == 17 && l >= 0x15) {
            unsigned sizeWord = rd16(t + 0x0C);
            unsigned mb = 0;
            if (sizeWord == 0 || sizeWord == 0xFFFF)          mb = 0;
            else if (sizeWord == 0x7FFF && l >= 0x20)         mb = rd32(t + 0x1C) & 0x7FFFFFFF;
            else if (sizeWord & 0x8000)                       mb = (sizeWord & 0x7FFF) / 1024;
            else                                              mb = sizeWord;
            if (mb) {
                ++modules;
                totalMB += mb;
                if (modules == 1) firstMB = mb; else if (mb != firstMB) sameSize = false;
                memType = t[0x12];
                unsigned sp = rd16(t + 0x15);
                if (l >= 0x22) { unsigned configured = rd16(t + 0x20); if (configured) sp = configured; }
                memSpeed = std::max(memSpeed, sp);
            }
        }

        // skip the string section (ends with a double NUL)
        while (s + 1 < end && !(s[0] == 0 && s[1] == 0)) ++s;
        s += 2;
        t = s;
        if (type == 127) break;
    }

    if (modules) {
        const wchar_t* tn = L"RAM";
        switch (memType) {
        case 0x14: tn = L"DDR";    break;  case 0x18: tn = L"DDR3";   break;
        case 0x1A: tn = L"DDR4";   break;  case 0x22: tn = L"DDR5";   break;
        case 0x1B: tn = L"LPDDR";  break;  case 0x1C: tn = L"LPDDR2"; break;
        case 0x1D: tn = L"LPDDR3"; break;  case 0x1E: tn = L"LPDDR4"; break;
        case 0x23: tn = L"LPDDR5"; break;
        default: break;
        }
        ramType = memSpeed ? str::format(L"%ls-%u", tn, memSpeed) : std::wstring(tn);
        ramDesc = sameSize ? str::format(L"%d x %u GB", modules, firstMB / 1024)
                           : str::format(L"%d mod. %u GB", modules, totalMB / 1024);
    }
}

}  // namespace coretemp
