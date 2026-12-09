#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// BinaryFile.h - Reads a whole binary file into a byte vector.

#include "core/Platform.h"

namespace ct {

inline std::vector<UCHAR> readBinaryFile(const std::wstring& path)
{
    // Vereiste 37: 2 useful unsigned chars or other better usage of memory efficient type
    // Firmware/module payloads are byte arrays; UCHAR avoids wasting 32-bit integers per byte.
    std::vector<UCHAR> data;
    std::unique_ptr<FILE, int (*)(FILE*)> f(_wfopen(path.c_str(), L"rb"), &std::fclose);
    if (!f) return data;
    std::fseek(f.get(), 0, SEEK_END);
    long sz = std::ftell(f.get());
    std::fseek(f.get(), 0, SEEK_SET);
    if (sz <= 0) return data;
    data.resize(static_cast<size_t>(sz));
    if (std::fread(data.data(), 1, data.size(), f.get()) != data.size()) data.clear();
    return data;
}

}  // namespace ct
