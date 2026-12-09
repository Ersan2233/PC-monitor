#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// PowerPlan.h - Switches the active Windows power plan.

#include "core/Platform.h"

namespace ct {

namespace power {
/* Standard Windows power plan GUIDs */
inline const GUID kHighPerformance = { 0x8c5e7fda, 0xe8bf, 0x4a96, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c } };
inline const GUID kBalanced        = { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } };

/* plan: 0 = Balanced, 1 = High performance */
inline void apply(int plan)
{
    PowerSetActiveScheme(nullptr, plan == 1 ? &kHighPerformance : &kBalanced);
}
}  // namespace power

}  // namespace ct
