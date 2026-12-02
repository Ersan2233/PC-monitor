// SmbiosInfo.h - board, BIOS, CPU socket and RAM modules read from the SMBIOS table
#ifndef CORETEMP_SMBIOSINFO_H
#define CORETEMP_SMBIOSINFO_H

#include <string>

namespace coretemp {

struct SmbiosInfo {
    std::wstring platform = L"--", board = L"--", bios = L"--";
    std::wstring ramType = L"--", ramDesc = L"--";

    void read();
};

}  // namespace coretemp

#endif  // CORETEMP_SMBIOSINFO_H
