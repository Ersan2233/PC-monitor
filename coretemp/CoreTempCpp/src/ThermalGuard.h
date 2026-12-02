// ThermalGuard.h - temperature alarm with averaging and hysteresis
#ifndef CORETEMP_THERMALGUARD_H
#define CORETEMP_THERMALGUARD_H

#include "HistoryBuffer.h"

#include <cstddef>

namespace coretemp {

class ThermalGuard {
public:
    enum class Event { None, Raised, Cleared };

    ThermalGuard();
    // Vereiste 30: 30. default values in function definition
    // window heeft een standaardwaarde: ThermalGuard(90.0) middelt over de laatste 5 metingen,
    // ThermalGuard(90.0, 10) over de laatste 10. Aanroepers geven enkel op wat afwijkt van het
    // gebruikelijke.
    explicit ThermalGuard(double thresholdCelsius, std::size_t window = 5);

    /* feed one new temperature; tells whether the alarm was just raised or cleared */
    Event update(double celsius);

    void   setThreshold(double celsius) { threshold_ = celsius; }
    double threshold() const { return threshold_; }
    double average() const { return history_.average(); }
    bool   alarmActive() const { return active_; }

private:
    double threshold_;
    HistoryBuffer<double> history_;   // composition: the guard owns a ring buffer
    bool   active_;
};

}  // namespace coretemp

#endif  // CORETEMP_THERMALGUARD_H
