// HardwareAccess.h - low level hardware access through kernel drivers
// (PawnIO = signed driver, preferred; WinRing0 = legacy driver, can be blocked by Defender)
#ifndef CORETEMP_HARDWAREACCESS_H
#define CORETEMP_HARDWAREACCESS_H

#include "Platform.h"
#include "WinUtil.h"

#include <stdexcept>
#include <string>

namespace coretemp {

// Vereiste 48: 48. useful exception handling
// Een driver openen kan om veel redenen mislukken (driver niet geïnstalleerd, modulebestand
// ontbreekt, geen administratorrechten). Zo'n fout wordt als HardwareException met een leesbare
// reden gegooid. CpuMonitor vangt ze op, probeert de volgende driver en valt uiteindelijk terug op
// de ACPI-sensor, en toont de reden in de statusregel, in plaats van te crashen of stil te falen.
class HardwareException : public std::runtime_error {
public:
    explicit HardwareException(const std::string& reason) : std::runtime_error(reason) {}
};

// Vereiste 2: 2. useful and correct abstraction (explain why)
// IMsrReader en ISmnReader zijn abstracte interfaces: ze beschrijven WAT je kan lezen (een CPU-
// register, een AMD SMN-register) en verbergen HOE (PawnIO of WinRing0). De sensorklassen kennen
// enkel de interface; een derde driver toevoegen vraagt geen wijziging in de sensoren.
class IMsrReader {
public:
    virtual ~IMsrReader() = default;
    /* reads a model specific register on the CPU(s) selected by affinityMask */
    virtual bool readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR affinityMask) = 0;
};

class ISmnReader {
public:
    virtual ~ISmnReader() = default;
    /* reads a register of the AMD System Management Network */
    virtual bool readSmn(DWORD address, DWORD& value) = 0;
};

/* runs the current thread on specific logical CPUs and restores it afterwards (RAII) */
class ScopedAffinity {
public:
    explicit ScopedAffinity(DWORD_PTR mask);
    ScopedAffinity(const ScopedAffinity&) = delete;
    ScopedAffinity& operator=(const ScopedAffinity&) = delete;
    ~ScopedAffinity();

private:
    DWORD_PTR previous_;
};

// Vereiste 4: 4. useful and correct inheritance (explain why)
// PawnIoModule en WinRing0 erven van IMsrReader en ISmnReader. Beide drivers zijn een registerlezer
// en kunnen overal gebruikt worden waar een lezer verwacht wordt; de code die registers uitleest
// staat maar één keer (in de sensorklassen).
// Vereiste 58: 58. useful (non trivial) usage of an external library (not Qt)
// PawnIO (PawnIOLib.dll + de ondertekende driver en de modules AMDFamily17.bin / IntelMSR.bin)
// geeft veilige toegang tot CPU-registers vanuit user mode. De bibliotheek wordt met LoadLibrary
// geladen en via pawnio_open / pawnio_load / pawnio_execute gebruikt. Andere externe bibliotheken:
// WinRing0, NVIDIA NVML en AMD ADL.
class PawnIoModule final : public IMsrReader, public ISmnReader {
public:
    PawnIoModule() = default;
    PawnIoModule(const PawnIoModule&) = delete;
    PawnIoModule& operator=(const PawnIoModule&) = delete;
    ~PawnIoModule();

    /* moduleFile: AMDFamily17.bin (AMD SMN) or IntelMSR.bin (Intel MSR). Throws HardwareException. */
    void open(const std::wstring& exeDir, const wchar_t* moduleFile);
    void close();

    bool readSmn(DWORD address, DWORD& value) override;
    bool readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR affinityMask) override;

private:
    using OpenFn  = HRESULT (WINAPI*)(HANDLE*);
    using LoadFn  = HRESULT (WINAPI*)(HANDLE, const UCHAR*, SIZE_T);
    using ExecFn  = HRESULT (WINAPI*)(HANDLE, const char*, const ULONG64*, SIZE_T, ULONG64*, SIZE_T, SIZE_T*);
    using CloseFn = HRESULT (WINAPI*)(HANDLE);

    bool call(const char* name, const ULONG64* in, SIZE_T inN, ULONG64* out, SIZE_T outN);

    Library lib_;
    HANDLE  handle_ = nullptr;
    ExecFn  exec_ = nullptr;
    CloseFn close_ = nullptr;
};

class WinRing0 final : public IMsrReader, public ISmnReader {
public:
    WinRing0() = default;
    WinRing0(const WinRing0&) = delete;
    WinRing0& operator=(const WinRing0&) = delete;
    ~WinRing0();

    /* Throws HardwareException when the DLL / driver cannot be started. */
    void open(const std::wstring& exeDir);
    void close();

    bool readMsr(DWORD msr, DWORD& lo, DWORD& hi, DWORD_PTR affinityMask) override;
    bool readSmn(DWORD address, DWORD& value) override;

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

}  // namespace coretemp

#endif  // CORETEMP_HARDWAREACCESS_H
