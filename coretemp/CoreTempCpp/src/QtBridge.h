// QtBridge.h - Qt classes that connect the measurements to their listeners with signals / slots.
// Only compiled when the project is built with Qt (qmake: DEFINES += CORETEMP_WITH_QT).
#ifndef CORETEMP_QTBRIDGE_H
#define CORETEMP_QTBRIDGE_H

#ifdef CORETEMP_WITH_QT

#include "CsvLogger.h"
#include "SensorSnapshot.h"
#include "ThermalGuard.h"

#include <QObject>

#include <functional>

namespace coretemp {

// Vereiste 51: 51. useful Qt class (self made)
// SensorBus is onze eigen klasse afgeleid van QObject (Q_OBJECT, door moc gegenereerde signalen).
// MainWindow geeft hem na elke meetronde een SensorSnapshot. De bus zendt die uit als signaal en
// draait de ThermalGuard; hij zendt thermalAlert of thermalRecovered uit als de temperatuur de
// limiet over- of onderschrijdt.
class SensorBus : public QObject {
    Q_OBJECT
public:
    explicit SensorBus(double alertCelsius, QObject* parent = nullptr);

    void publish(const SensorSnapshot& snapshot);
    void setAlertThreshold(double celsius) { guard_.setThreshold(celsius); }

signals:
    void snapshotReady(const SensorSnapshot& snapshot);
    void thermalAlert(double averageCelsius);
    void thermalRecovered();

private:
    ThermalGuard guard_;
};

/* Qt wrapper around the plain C++ CsvLogger: the slot writes every published snapshot */
class CsvLoggerQt : public QObject {
    Q_OBJECT
public:
    explicit CsvLoggerQt(QObject* parent = nullptr);
    CsvLogger& logger() { return logger_; }

public slots:
    void onSnapshot(const SensorSnapshot& snapshot);

private:
    CsvLogger logger_;
};

/* Slots that forward an alarm to the window (through std::function, so no Win32 code in here) */
class AlertRelay : public QObject {
    Q_OBJECT
public:
    AlertRelay(std::function<void(double)> onRaised, std::function<void()> onCleared, QObject* parent = nullptr);

public slots:
    void onAlert(double averageCelsius);
    void onRecovered();

private:
    std::function<void(double)> onRaised_;
    std::function<void()>       onCleared_;
};

}  // namespace coretemp

#endif  // CORETEMP_WITH_QT

#endif  // CORETEMP_QTBRIDGE_H
