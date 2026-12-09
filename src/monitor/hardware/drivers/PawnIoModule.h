#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// PawnIoModule.h - PawnIO driver backend (preferred, signed driver).

#include "core/Platform.h"
#include "core/Win32Handles.h"
#include "core/BinaryFile.h"
#include "hardware/drivers/HardwareInterfaces.h"

namespace ct {

// Vereiste 58: useful (non trivial) usage of an external library (not Qt)
// PawnIO is dynamically loaded and used for real MSR/SMN hardware register access.
// Vereiste 4: useful and correct inheritance (explain why)
// PawnIoModule and WinRing0 inherit the common CPU/chipset sensor interfaces so
// the CPU monitor can use either supported driver through the same contract.
// Vereiste 5: useful and correct polymorphism (explain why)
// CpuMonitor stores base-interface pointers; virtual calls dispatch to the
// active PawnIO or WinRing0 implementation at runtime.
class PawnIoModule final : public IMsrReader, public ISmnReader {
public:
    PawnIoModule() = default;
    PawnIoModule(const PawnIoModule&) = delete;
    PawnIoModule& operator=(const PawnIoModule&) = delete;
    ~PawnIoModule() { close(); }

    /* moduleFile: AMDFamily17.bin (AMD SMN) or IntelMSR.bin (Intel MSR) */
    bool open(const std::wstring& exeDir, const wchar_t* moduleFile)
    {
        close();
        if (!lib_.load((exeDir + L"PawnIOLib.dll").c_str()) &&
            !lib_.load(L"C:\\Program Files\\PawnIO\\PawnIOLib.dll"))
            return false;

        auto openFn = lib_.proc<OpenFn>("pawnio_open");
        auto loadFn = lib_.proc<LoadFn>("pawnio_load");
        exec_       = lib_.proc<ExecFn>("pawnio_execute");
        close_      = lib_.proc<CloseFn>("pawnio_close");
        if (!openFn || !loadFn || !exec_) { close(); return false; }

        std::vector<UCHAR> blob = readBinaryFile(exeDir + moduleFile);
        if (blob.empty()) { close(); return false; }

        HANDLE h = nullptr;
        if (openFn(&h) != 0) { close(); return false; }
        if (loadFn(h, blob.data(), blob.size()) != 0) {
            if (close_) close_(h);
            close();
            return false;
        }
        handle_ = h;
        return true;
    }

    void close()
    {
        if (handle_ && close_) close_(handle_);
        handle_ = nullptr;
        exec_ = nullptr;
        close_ = nullptr;
        lib_.reset();
    }

    // Vereiste 59: project that communicates (e.g. UART, BT) with hardware
    // These driver commands read the CPU's MSR and AMD chipset SMN registers.
    bool readSmn(DWORD address, DWORD& value) override
    {
        ULONG64 in[1] = { address }, out[1] = { 0 };
        if (!call("ioctl_read_smn", in, 1, out, 1)) return false;
        value = static_cast<DWORD>(out[0]);
        return true;
    }

    bool readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR affinityMask) override
    {
        ScopedAffinity pin(affinityMask);   // PawnIO runs the read on the calling CPU
        ULONG64 in[1] = { msr }, out[1] = { 0 };
        if (!call("ioctl_read_msr", in, 1, out, 1)) return false;
        lo = static_cast<DWORD>(out[0] & 0xFFFFFFFFu);
        hi = static_cast<DWORD>(out[0] >> 32);
        return true;
    }

private:
    using OpenFn  = HRESULT (WINAPI*)(HANDLE*);
    using LoadFn  = HRESULT (WINAPI*)(HANDLE, const UCHAR*, SIZE_T);
    using ExecFn  = HRESULT (WINAPI*)(HANDLE, const char*, const ULONG64*, SIZE_T, ULONG64*, SIZE_T, SIZE_T*);
    using CloseFn = HRESULT (WINAPI*)(HANDLE);

    bool call(const char* name, const ULONG64* in, SIZE_T inN, ULONG64* out, SIZE_T outN)
    {
        if (!handle_ || !exec_) return false;
        SIZE_T returned = 0;
        return exec_(handle_, name, in, inN, out, outN, &returned) == 0;
    }

    Library  lib_;
    HANDLE   handle_ = nullptr;
    ExecFn   exec_ = nullptr;
    CloseFn  close_ = nullptr;
};

}  // namespace ct
