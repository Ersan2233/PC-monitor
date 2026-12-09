#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// SmbiosInfo.h - SMBIOS data (board, BIOS, socket, RAM modules).

#include "core/Platform.h"

namespace ct {

/* ======================================================================
 *  SMBIOS (board, BIOS, socket, RAM modules)
 * ====================================================================== */
struct SmbiosInfo {
    std::wstring platform = L"--", board = L"--", bios = L"--";
    std::wstring ramType = L"--", ramDesc = L"--";

    void read();
};

}  // namespace ct
