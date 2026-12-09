#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// ByteReaders.h - Reads little-endian integers from raw byte buffers (SMBIOS tables, NVMe logs).

#include "core/Platform.h"

namespace ct {

/* memcpy avoids unaligned-access undefined behaviour on raw hardware buffers */
inline unsigned rd16(const BYTE* p) { unsigned short v; std::memcpy(&v, p, 2); return v; }
inline DWORD    rd32(const BYTE* p) { DWORD v; std::memcpy(&v, p, 4); return v; }

}  // namespace ct
