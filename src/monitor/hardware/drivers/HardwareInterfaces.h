#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// HardwareInterfaces.h - Abstract hardware-access contracts (MSR / SMN readers) and ScopedAffinity.

#include "core/Platform.h"

namespace ct {

/* ======================================================================
 *  Low level hardware access (kernel drivers)
 *  PawnIO (preferred, signed) or WinRing0 (legacy, may be blocked by Defender)
 * ====================================================================== */
// Vereiste 7: useful and correct base class
// Vereiste 8: useful and correct abstract base class
// Vereiste 9: useful and correct virtual function
// Vereiste 2: useful and correct abstraction (explain why)
// Hardware access is abstracted behind this contract so CPU monitoring does not
// depend on whether PawnIO or WinRing0 provides the actual register read.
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

/* runs the current thread on specific logical CPUs and restores it afterwards */
class ScopedAffinity {
public:
    explicit ScopedAffinity(DWORD_PTR mask) : previous_(SetThreadAffinityMask(GetCurrentThread(), mask)) {}
    ScopedAffinity(const ScopedAffinity&) = delete;
    ScopedAffinity& operator=(const ScopedAffinity&) = delete;
    ~ScopedAffinity() { if (previous_) SetThreadAffinityMask(GetCurrentThread(), previous_); }
private:
    DWORD_PTR previous_;
};

}  // namespace ct
