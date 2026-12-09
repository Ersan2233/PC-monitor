#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// CpuId.h - CPUID wrapper.

#include "core/Platform.h"

namespace ct {

/* CPUID wrapper. Own implementation because <intrin.h> and GCC's <cpuid.h>
 * both declare __cpuidex and clash in newer MinGW versions. */
inline void queryCpuid(int r[4], unsigned leaf, unsigned sub)
{
#ifdef _MSC_VER
    __cpuidex(r, static_cast<int>(leaf), static_cast<int>(sub));
#else
    unsigned a, b, c, d;
    __asm__ __volatile__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(leaf), "c"(sub));
    r[0] = static_cast<int>(a); r[1] = static_cast<int>(b);
    r[2] = static_cast<int>(c); r[3] = static_cast<int>(d);
#endif
}

}  // namespace ct
