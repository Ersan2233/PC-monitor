#include "QtBridge.h"

#ifdef CORETEMP_WITH_QT

namespace coretemp {

SensorBus::SensorBus(double alertCelsius, QObject* parent)
    : QObject(parent), guard_(alertCelsius)
{
}

void SensorBus::publish(const SensorSnapshot& snapshot)
{
    emit snapshotReady(snapshot);
    double hottest = 0.0;
    if (!snapshot.hottest(hottest)) return;
    switch (guard_.update(hottest)) {
    case ThermalGuard::Event::Raised:  emit thermalAlert(guard_.average()); break;
    case ThermalGuard::Event::Cleared: emit thermalRecovered(); break;
    case ThermalGuard::Event::None:    break;
    }
}

CsvLoggerQt::CsvLoggerQt(QObject* parent) : QObject(parent), logger_() {}

void CsvLoggerQt::onSnapshot(const SensorSnapshot& snapshot)
{
    logger_.onSnapshot(snapshot);
}

AlertRelay::AlertRelay(std::function<void(double)> onRaised, std::function<void()> onCleared, QObject* parent)
    : QObject(parent), onRaised_(std::move(onRaised)), onCleared_(std::move(onCleared))
{
}

void AlertRelay::onAlert(double averageCelsius)
{
    if (onRaised_) onRaised_(averageCelsius);
}

void AlertRelay::onRecovered()
{
    if (onCleared_) onCleared_();
}

}  // namespace coretemp

#endif  // CORETEMP_WITH_QT
