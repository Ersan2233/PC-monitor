#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// WinRing0.h - WinRing0 driver backend (legacy fallback).

#include "core/Platform.h"
#include "core/Win32Handles.h"
#include "hardware/drivers/HardwareInterfaces.h"

namespace ct {

// The optional WinRing0 vendor DLL is a second concrete implementation of the
// hardware-reader abstractions. NVML and AMD ADL are loaded dynamically below.
class WinRing0 final : public IMsrReader, public ISmnReader {
public:
    WinRing0() = default;
    WinRing0(const WinRing0&) = delete;
    WinRing0& operator=(const WinRing0&) = delete;
    ~WinRing0() { close(); }

    bool open(const std::wstring& exeDir)
    {
        close();
        if (!lib_.load((exeDir + L"WinRing0x64.dll").c_str())) return false;
        auto init   = lib_.proc<BOOL  (WINAPI*)(void)>("InitializeOls");
        auto status = lib_.proc<DWORD (WINAPI*)(void)>("GetDllStatus");
        deinit_ = lib_.proc<void (WINAPI*)(void)>("DeinitializeOls");
        rdmsr_  = lib_.proc<RdmsrFn>("RdmsrTx");
        wrPci_  = lib_.proc<WrPciFn>("WritePciConfigDword");
        rdPci_  = lib_.proc<RdPciFn>("ReadPciConfigDword");
        if (!init || !status || !deinit_) { close(); return false; }
        if (!init() || status() != 0) { close(); return false; }
        initialized_ = true;
        return true;
    }

    void close()
    {
        if (initialized_ && deinit_) deinit_();
        initialized_ = false;
        deinit_ = nullptr; rdmsr_ = nullptr; wrPci_ = nullptr; rdPci_ = nullptr;
        lib_.reset();
    }

    bool readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR affinityMask) override
    {
        return rdmsr_ && rdmsr_(msr, &lo, &hi, affinityMask);
    }

    bool readSmn(DWORD address, DWORD& value) override
    {
        if (!wrPci_ || !rdPci_) return false;
        wrPci_(0x00, 0x60, address);
        value = rdPci_(0x00, 0x64);
        return true;
    }

private:
    using RdmsrFn = BOOL  (WINAPI*)(DWORD, PDWORD, PDWORD, DWORD_PTR);
    using WrPciFn = VOID  (WINAPI*)(DWORD, BYTE, DWORD);
    using RdPciFn = DWORD (WINAPI*)(DWORD, BYTE);

    Library lib_;
    void (WINAPI* deinit_)(void) = nullptr;
    RdmsrFn rdmsr_ = nullptr;
    WrPciFn wrPci_ = nullptr;
    RdPciFn rdPci_ = nullptr;
    bool    initialized_ = false;
};

}  // namespace ct
