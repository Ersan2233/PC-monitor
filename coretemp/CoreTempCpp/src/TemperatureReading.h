// TemperatureReading.h - one temperature sensor value with its min / max
#ifndef CORETEMP_TEMPERATUREREADING_H
#define CORETEMP_TEMPERATUREREADING_H

#include "MinMaxTracker.h"

#include <ostream>

namespace coretemp {

// Vereiste 3: 3. useful and correct encapsulation (explain why)
// Alle gegevensleden zijn private. Buitenstaanders kunnen de toestand enkel wijzigen via update(),
// invalidate() en resetRange(), die 'geldig', 'huidig' en het min/max-bereik consistent houden (een
// meting kan nooit een minimum hebben dat groter is dan het maximum). Lezers gebruiken de const
// getters.
class TemperatureReading {
public:
    TemperatureReading();                                  // default constructor
    explicit TemperatureReading(int cpuIndex);             // parameterized constructor
    TemperatureReading(const TemperatureReading& other);   // copy constructor
    TemperatureReading& operator=(const TemperatureReading& other);

    void update(double celsius);   // new valid measurement (also updates min / max)
    void invalidate();             // sensor could not be read this time
    void resetRange();             // forget min / max (menu "Reset Min/Max")

    bool   valid() const { return valid_; }
    double current() const { return current_; }
    const MinMaxTracker<double>& range() const { return range_; }
    int    cpuIndex() const { return cpuIndex_; }

    // Vereiste 35: 35. useful friend function or class
    // De stream-operator heeft geen publieke tekstgetter nodig: als friend schrijft hij de private
    // toestand rechtstreeks uit. CsvLogger gebruikt hem om elke sensor als één CSV-cel te
    // schrijven.
    friend std::ostream& operator<<(std::ostream& os, const TemperatureReading& reading);

private:
    double                current_;
    bool                  valid_;
    int                   cpuIndex_;   // logical CPU that is used for the MSR read (Intel)
    MinMaxTracker<double> range_;
};

}  // namespace coretemp

#endif  // CORETEMP_TEMPERATUREREADING_H
