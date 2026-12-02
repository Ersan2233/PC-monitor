#include "ThermalGuard.h"

#include "Config.h"

namespace coretemp {

// Vereiste 26: 26. constructor forwarding
// Constructor forwarding: de standaardconstructor stuurt door naar de constructor met drempel 85
// °C.
ThermalGuard::ThermalGuard() : ThermalGuard(static_cast<double>(Config::kAlertDefault)) {}

ThermalGuard::ThermalGuard(double thresholdCelsius, std::size_t window)
    : threshold_(thresholdCelsius), history_(window), active_(false)
{
}

ThermalGuard::Event ThermalGuard::update(double celsius)
{
    history_.push(celsius);
    const double avg = history_.average();       // average of the last N samples: ignores one-sample spikes
    if (!active_ && avg >= threshold_) {
        active_ = true;
        return Event::Raised;
    }
    if (active_ && avg <= threshold_ - 5.0) {    // 5 degrees hysteresis so the alarm does not flicker
        active_ = false;
        return Event::Cleared;
    }
    return Event::None;
}

}  // namespace coretemp
