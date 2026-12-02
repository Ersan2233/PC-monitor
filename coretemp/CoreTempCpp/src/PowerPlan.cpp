#include "PowerPlan.h"

#include "Platform.h"
#include <powrprof.h>

namespace coretemp {
namespace power {

void apply(Plan plan)
{
    // Standard Windows power plan GUIDs (function-local, so there are no global variables)
    static const GUID highPerformance = { 0x8c5e7fda, 0xe8bf, 0x4a96, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c } };
    static const GUID balanced        = { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } };
    PowerSetActiveScheme(nullptr, plan == Plan::HighPerformance ? &highPerformance : &balanced);
}

void apply(int planIndex)
{
    apply(planIndex == 1 ? Plan::HighPerformance : Plan::Balanced);
}

}  // namespace power
}  // namespace coretemp
