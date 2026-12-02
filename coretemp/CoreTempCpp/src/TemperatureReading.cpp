#include "TemperatureReading.h"

#include <iomanip>

namespace coretemp {

// Vereiste 21: 21. at least 2 default constructors
// Standaardconstructor: een meting die nog niet geldig is (waarde 0, sensorindex 0), zodat een
// vector van metingen aangemaakt kan worden voor sensoren die nog niet gelezen zijn.
// Vereiste 25: 25. member initialization in constructors (the stuff behind a colon)
// Ledeninitialisatie achter de dubbelepunt: current_, valid_, cpuIndex_ en range_ krijgen hun
// beginwaarde nog voor de body start.
TemperatureReading::TemperatureReading()
    : current_(0.0), valid_(false), cpuIndex_(0), range_()
{
}

// Vereiste 22: 22. at least 2 parameterized constructors
// Geparametriseerde constructor: een meting voor een specifieke logische CPU (Intel leest per kern
// een eigen sensor).
// Vereiste 26: 26. constructor forwarding
// Constructor forwarding: deze constructor roept de standaardconstructor aan, zodat de beginstaat
// op precies één plaats gedefinieerd is.
TemperatureReading::TemperatureReading(int cpuIndex)
    : TemperatureReading()
{
    cpuIndex_ = cpuIndex;
}

TemperatureReading::TemperatureReading(const TemperatureReading& other)
    : current_(other.current_), valid_(other.valid_), cpuIndex_(other.cpuIndex_), range_(other.range_)
{
}

TemperatureReading& TemperatureReading::operator=(const TemperatureReading& other)
{
    if (this != &other) {
        current_ = other.current_;
        valid_ = other.valid_;
        cpuIndex_ = other.cpuIndex_;
        range_ = other.range_;
    }
    return *this;
}

// Vereiste 29: 29. useful member function
// update() is de enige plaats waar een nieuwe meting het object binnenkomt: ze bewaart de waarde,
// markeert de meting als geldig en voedt de min/max-tracker. Elke sensorklasse roept ze aan, zodat
// niemand één van die drie stappen kan vergeten.
void TemperatureReading::update(double celsius)
{
    current_ = celsius;
    valid_ = true;
    range_.add(celsius);
}

void TemperatureReading::invalidate() { valid_ = false; }

void TemperatureReading::resetRange() { range_.reset(); }

std::ostream& operator<<(std::ostream& os, const TemperatureReading& reading)
{
    if (reading.valid_) os << std::fixed << std::setprecision(1) << reading.current_;
    return os;   // an invalid sensor is written as an empty CSV cell
}

}  // namespace coretemp
