// PowerPlan.h - switch between the Windows power plans
#ifndef CORETEMP_POWERPLAN_H
#define CORETEMP_POWERPLAN_H

namespace coretemp {
namespace power {

enum class Plan : int { Balanced = 0, HighPerformance = 1 };

void apply(Plan plan);
void apply(int planIndex);   // from the saved setting (0 = balanced, 1 = high performance)

}  // namespace power
}  // namespace coretemp

#endif  // CORETEMP_POWERPLAN_H
