// WinUtil.h - RAII wrappers around Win32 resources (handles, DLLs, GDI objects)
#ifndef CORETEMP_WINUTIL_H
#define CORETEMP_WINUTIL_H

#include "Platform.h"

#include <memory>
#include <string>
#include <vector>

namespace coretemp {

/* closes a Win32 HANDLE automatically */
struct HandleCloser {
    void operator()(void* h) const noexcept { if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h); }
};
using UniqueHandle = std::unique_ptr<void, HandleCloser>;

inline UniqueHandle makeHandle(HANDLE raw)
{
    return UniqueHandle(raw == INVALID_HANDLE_VALUE ? nullptr : raw);
}

/* deletes a GDI object (font, brush) automatically */
struct GdiDeleter {
    void operator()(void* o) const noexcept { if (o) DeleteObject(static_cast<HGDIOBJ>(o)); }
};
using UniqueGdi = std::unique_ptr<void, GdiDeleter>;

/* typed GetProcAddress */
template <typename Fn>
Fn getProc(HMODULE module, const char* name)
{
    if (module == nullptr) return nullptr;
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(module, name)));
}

/* owns a loaded DLL (FreeLibrary in the destructor) */
class Library {
public:
    Library() = default;
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;
    ~Library() { reset(); }

    bool load(const wchar_t* path)
    {
        reset();
        module_ = LoadLibraryW(path);
        return module_ != nullptr;
    }
    void reset()
    {
        if (module_ != nullptr) { FreeLibrary(module_); module_ = nullptr; }
    }
    explicit operator bool() const { return module_ != nullptr; }
    template <typename Fn> Fn proc(const char* name) const { return getProc<Fn>(module_, name); }

private:
    HMODULE module_ = nullptr;
};

/* reads a whole file with std::ifstream; throws std::runtime_error when it cannot be read */
std::vector<unsigned char> readBinaryFile(const std::wstring& path);

/* folder of the running exe, including the trailing backslash */
std::wstring executableDirectory();

}  // namespace coretemp

#endif  // CORETEMP_WINUTIL_H
