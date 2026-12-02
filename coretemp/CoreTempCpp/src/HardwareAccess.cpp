#include "HardwareAccess.h"

#include <stdexcept>
#include <vector>

namespace coretemp {

/* ---- ScopedAffinity ---- */
ScopedAffinity::ScopedAffinity(DWORD_PTR mask)
    : previous_(SetThreadAffinityMask(GetCurrentThread(), mask))
{
}

ScopedAffinity::~ScopedAffinity()
{
    if (previous_ != 0) SetThreadAffinityMask(GetCurrentThread(), previous_);
}

/* ---- PawnIoModule ---- */
PawnIoModule::~PawnIoModule() { close(); }

void PawnIoModule::open(const std::wstring& exeDir, const wchar_t* moduleFile)
{
    close();
    if (!lib_.load((exeDir + L"PawnIOLib.dll").c_str()) &&
        !lib_.load(L"C:\\Program Files\\PawnIO\\PawnIOLib.dll"))
        throw HardwareException("PawnIO is not installed (PawnIOLib.dll not found)");

    auto openFn = lib_.proc<OpenFn>("pawnio_open");
    auto loadFn = lib_.proc<LoadFn>("pawnio_load");
    exec_       = lib_.proc<ExecFn>("pawnio_execute");
    close_      = lib_.proc<CloseFn>("pawnio_close");
    if (openFn == nullptr || loadFn == nullptr || exec_ == nullptr) {
        close();
        throw HardwareException("PawnIOLib.dll has an unexpected interface");
    }

    std::vector<unsigned char> blob;
    try {
        blob = readBinaryFile(exeDir + moduleFile);
    } catch (const std::runtime_error&) {
        close();
        throw HardwareException("PawnIO module file not found next to the exe");
    }

    HANDLE h = nullptr;
    if (openFn(&h) != 0) {
        close();
        throw HardwareException("PawnIO driver is not running (administrator rights needed)");
    }
    if (loadFn(h, blob.data(), blob.size()) != 0) {
        if (close_ != nullptr) close_(h);
        close();
        throw HardwareException("PawnIO refused the module file");
    }
    handle_ = h;
}

void PawnIoModule::close()
{
    if (handle_ != nullptr && close_ != nullptr) close_(handle_);
    handle_ = nullptr;
    exec_ = nullptr;
    close_ = nullptr;
    lib_.reset();
}

bool PawnIoModule::readSmn(DWORD address, DWORD& value)
{
    ULONG64 in[1] = { address }, out[1] = { 0 };
    if (!call("ioctl_read_smn", in, 1, out, 1)) return false;
    value = static_cast<DWORD>(out[0]);
    return true;
}

bool PawnIoModule::readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR affinityMask)
{
    ScopedAffinity pin(affinityMask);   // PawnIO runs the read on the calling CPU
    ULONG64 in[1] = { msr }, out[1] = { 0 };
    if (!call("ioctl_read_msr", in, 1, out, 1)) return false;
    lo = static_cast<DWORD>(out[0] & 0xFFFFFFFFu);
    hi = static_cast<DWORD>(out[0] >> 32);
    return true;
}

bool PawnIoModule::call(const char* name, const ULONG64* in, SIZE_T inN, ULONG64* out, SIZE_T outN)
{
    if (handle_ == nullptr || exec_ == nullptr) return false;
    SIZE_T returned = 0;
    return exec_(handle_, name, in, inN, out, outN, &returned) == 0;
}

/* ---- WinRing0 ---- */
WinRing0::~WinRing0() { close(); }

void WinRing0::open(const std::wstring& exeDir)
{
    close();
    if (!lib_.load((exeDir + L"WinRing0x64.dll").c_str()))
        throw HardwareException("WinRing0x64.dll not found next to the exe");
    auto init   = lib_.proc<BOOL  (WINAPI*)(void)>("InitializeOls");
    auto status = lib_.proc<DWORD (WINAPI*)(void)>("GetDllStatus");
    deinit_ = lib_.proc<void (WINAPI*)(void)>("DeinitializeOls");
    rdmsr_  = lib_.proc<RdmsrFn>("RdmsrTx");
    wrPci_  = lib_.proc<WrPciFn>("WritePciConfigDword");
    rdPci_  = lib_.proc<RdPciFn>("ReadPciConfigDword");
    if (init == nullptr || status == nullptr || deinit_ == nullptr) {
        close();
        throw HardwareException("WinRing0x64.dll has an unexpected interface");
    }
    if (!init() || status() != 0) {
        close();
        throw HardwareException("WinRing0 driver could not start (blocked by Windows Defender?)");
    }
    initialized_ = true;
}

void WinRing0::close()
{
    if (initialized_ && deinit_ != nullptr) deinit_();
    initialized_ = false;
    deinit_ = nullptr; rdmsr_ = nullptr; wrPci_ = nullptr; rdPci_ = nullptr;
    lib_.reset();
}

bool WinRing0::readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR affinityMask)
{
    return rdmsr_ != nullptr && rdmsr_(msr, &lo, &hi, affinityMask);
}

bool WinRing0::readSmn(DWORD address, DWORD& value)
{
    if (wrPci_ == nullptr || rdPci_ == nullptr) return false;
    wrPci_(0x00, 0x60, address);
    value = rdPci_(0x00, 0x64);
    return true;
}

}  // namespace coretemp
