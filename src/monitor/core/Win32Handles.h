#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// Win32Handles.h - RAII wrappers for Win32 handles and loaded DLLs.

#include "core/Platform.h"

namespace ct {

/* closes a Win32 HANDLE automatically */
// Vereiste 40: 2 useful and correct smart pointers
// UniqueHandle and the unique_ptr FILE/GDI deleters guarantee cleanup on every return path.
struct HandleCloser {
    void operator()(void* h) const noexcept { if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h); }
};
using UniqueHandle = std::unique_ptr<void, HandleCloser>;

// Vereiste 46: useful usage of nullptr
// Invalid Win32 handles are converted to nullptr so the RAII owner is safely empty.
inline UniqueHandle makeHandle(HANDLE raw)
{
    return UniqueHandle(raw == INVALID_HANDLE_VALUE ? nullptr : raw);
}

template <typename Fn>
Fn getProc(HMODULE module, const char* name)
{
    if (!module) return nullptr;
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(module, name)));
}

/* owns a loaded DLL */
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
        if (module_) { FreeLibrary(module_); module_ = nullptr; }
    }
    explicit operator bool() const { return module_ != nullptr; }
    template <typename Fn> Fn proc(const char* name) const { return getProc<Fn>(module_, name); }

private:
    HMODULE module_ = nullptr;
};

}  // namespace ct
