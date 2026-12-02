#include "WinUtil.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace coretemp {

// Vereiste 47: 47. useful usage of (modern) file-I/O
// std::ifstream + std::filesystem::path: leest het PawnIO-modulebestand binair. De stream sluit
// zichzelf (RAII) en fouten worden met excepties gemeld in plaats van met returncodes die genegeerd
// kunnen worden.
std::vector<unsigned char> readBinaryFile(const std::wstring& path)
{
    std::ifstream file(std::filesystem::path(path), std::ios::binary | std::ios::ate);
    if (!file) throw std::runtime_error("cannot open file");
    const std::streamsize size = file.tellg();
    if (size <= 0) throw std::runtime_error("file is empty");
    std::vector<unsigned char> data(static_cast<size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(data.data()), size)) throw std::runtime_error("read error");
    return data;
}

std::wstring executableDirectory()
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir(path, n);
    size_t slash = dir.find_last_of(L'\\');
    if (slash != std::wstring::npos) dir.resize(slash + 1);
    return dir;
}

}  // namespace coretemp
