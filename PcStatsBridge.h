#pragma once

// Vereiste 13: correct protections (for header files)
// Vereiste 51: useful Qt class (self made)
// PcStatsBridge translates the monitor's shared-memory snapshot into typed QML properties and component details.
// Vereiste 52: useful usage of signals/slots
// refresh() and selectComponent() are slots; signals notify QML when readings or the selected component change.

#include <QObject>
#include <QString>
#include <algorithm>

#include "PcTelemetryShared.h"

namespace ct::viewer {

class PcStatsBridge final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY statsChanged)
    Q_PROPERTY(QString connectionStatus READ connectionStatus NOTIFY statsChanged)
    Q_PROPERTY(double cpuTemp READ cpuTemp NOTIFY statsChanged)
    Q_PROPERTY(double cpuLoad READ cpuLoad NOTIFY statsChanged)
    Q_PROPERTY(double gpuTemp READ gpuTemp NOTIFY statsChanged)
    Q_PROPERTY(double gpuLoad READ gpuLoad NOTIFY statsChanged)
    Q_PROPERTY(double gpuFanPercent READ gpuFanPercent NOTIFY statsChanged)
    Q_PROPERTY(double ramUsage READ ramUsage NOTIFY statsChanged)
    Q_PROPERTY(bool cpuTempAvailable READ cpuTempAvailable NOTIFY statsChanged)
    Q_PROPERTY(bool cpuLoadAvailable READ cpuLoadAvailable NOTIFY statsChanged)
    Q_PROPERTY(bool gpuAvailable READ gpuAvailable NOTIFY statsChanged)
    Q_PROPERTY(bool gpuTempAvailable READ gpuTempAvailable NOTIFY statsChanged)
    Q_PROPERTY(bool gpuLoadAvailable READ gpuLoadAvailable NOTIFY statsChanged)
    Q_PROPERTY(bool gpuFanAvailable READ gpuFanAvailable NOTIFY statsChanged)
    Q_PROPERTY(bool ramAvailable READ ramAvailable NOTIFY statsChanged)
    Q_PROPERTY(QString cpuModel READ cpuModel NOTIFY statsChanged)
    Q_PROPERTY(QString gpuModel READ gpuModel NOTIFY statsChanged)
    Q_PROPERTY(QString motherboardModel READ motherboardModel NOTIFY statsChanged)
    Q_PROPERTY(QString storageModel READ storageModel NOTIFY statsChanged)
    Q_PROPERTY(QString selectedComponent READ selectedComponent NOTIFY selectionChanged)
    Q_PROPERTY(QString detailText READ detailText NOTIFY detailsChanged)

public:
    explicit PcStatsBridge(QObject* parent = nullptr) : QObject(parent) {}

    bool connected() const noexcept { return connected_; }
    QString connectionStatus() const {
        return connected_ ? QStringLiteral("LIVE SENSOR LINK")
                          : QStringLiteral("WAITING FOR CORE TEMP MONITOR");
    }

    double cpuTemp() const noexcept { return snapshot_.cpuTemp; }
    double cpuLoad() const noexcept { return snapshot_.cpuLoad; }
    double gpuTemp() const noexcept { return snapshot_.gpuTemp; }
    double gpuLoad() const noexcept { return snapshot_.gpuLoad; }
    double gpuFanPercent() const noexcept { return snapshot_.gpuFanPercent; }
    double ramUsage() const noexcept { return snapshot_.ramUsage; }

    bool cpuTempAvailable() const noexcept { return connected_ && snapshot_.cpuTempAvailable != 0; }
    bool cpuLoadAvailable() const noexcept { return connected_ && snapshot_.cpuLoadAvailable != 0; }
    bool gpuAvailable() const noexcept { return connected_ && snapshot_.gpuAvailable != 0; }
    bool gpuTempAvailable() const noexcept { return connected_ && snapshot_.gpuTempAvailable != 0; }
    bool gpuLoadAvailable() const noexcept { return connected_ && snapshot_.gpuLoadAvailable != 0; }
    bool gpuFanAvailable() const noexcept { return connected_ && snapshot_.gpuFanAvailable != 0; }
    bool ramAvailable() const noexcept { return connected_ && snapshot_.ramAvailable != 0; }

    QString cpuModel() const { return text(snapshot_.cpuModel); }
    QString gpuModel() const { return text(snapshot_.gpuModel); }
    QString motherboardModel() const { return text(snapshot_.motherboardModel); }
    QString storageModel() const { return text(snapshot_.storageModel); }
    QString selectedComponent() const { return selectedComponent_; }

    QString detailText() const {
        if (!connected_)
            return QStringLiteral("Start CoreTemp.exe first.\n\nThe 3D viewer receives live readings from the monitor through Windows shared memory.\n\nNo sample temperatures are fabricated.");

        const auto value = [](bool valid, double number, const QString& suffix, int decimals = 0) {
            return valid ? QString::number(number, 'f', decimals) + suffix : QStringLiteral("N/A");
        };
        if (selectedComponent_ == QStringLiteral("CPU")) {
            return QStringLiteral("Model: %1\nTemperature: %2\nLoad: %3\nPackage power: %4\n\nValues are read from the CoreTemp CPU monitor.")
                .arg(cpuModel())
                .arg(value(cpuTempAvailable(), snapshot_.cpuTemp, QStringLiteral(" °C")))
                .arg(value(cpuLoadAvailable(), snapshot_.cpuLoad, QStringLiteral(" %")))
                .arg(value(snapshot_.cpuPowerAvailable != 0, snapshot_.cpuPower, QStringLiteral(" W"), 1));
        }
        if (selectedComponent_ == QStringLiteral("GPU")) {
            const QString vram = snapshot_.gpuVramAvailable
                ? QStringLiteral("%1 / %2 GB")
                    .arg(snapshot_.gpuVramUsedBytes / 1073741824.0, 0, 'f', 1)
                    .arg(snapshot_.gpuVramTotalBytes / 1073741824.0, 0, 'f', 1)
                : QStringLiteral("N/A");
            return QStringLiteral("Model: %1\nTemperature: %2\nLoad: %3\nFan: %4\nPower: %5\nVRAM used / total: %6")
                .arg(gpuModel())
                .arg(value(gpuTempAvailable(), snapshot_.gpuTemp, QStringLiteral(" °C")))
                .arg(value(gpuLoadAvailable(), snapshot_.gpuLoad, QStringLiteral(" %")))
                .arg(value(gpuFanAvailable(), snapshot_.gpuFanPercent, QStringLiteral(" %")))
                .arg(value(snapshot_.gpuPowerAvailable != 0, snapshot_.gpuPower, QStringLiteral(" W"), 1))
                .arg(vram);
        }
        if (selectedComponent_ == QStringLiteral("RAM")) {
            const QString used = snapshot_.ramAvailable
                ? QStringLiteral("%1 / %2 GB")
                    .arg(snapshot_.ramUsedBytes / 1073741824.0, 0, 'f', 1)
                    .arg(snapshot_.ramTotalBytes / 1073741824.0, 0, 'f', 1)
                : QStringLiteral("N/A");
            return QStringLiteral("Usage: %1\nUsed / total: %2")
                .arg(value(ramAvailable(), snapshot_.ramUsage, QStringLiteral(" %")))
                .arg(used);
        }
        if (selectedComponent_ == QStringLiteral("Motherboard"))
            return QStringLiteral("Board: %1\nCPU platform: %2")
                .arg(motherboardModel(), connected_ ? QStringLiteral("SMBIOS") : QStringLiteral("N/A"));
        if (selectedComponent_ == QStringLiteral("Storage"))
            return QStringLiteral("Drive: %1\nTemperature: %2")
                .arg(storageModel())
                .arg(snapshot_.storageTempAvailable
                    ? QString::number(snapshot_.storageTempC) + QStringLiteral(" °C")
                    : QStringLiteral("N/A"));
        if (selectedComponent_ == QStringLiteral("PSU"))
            return QStringLiteral("PSU telemetry is not exposed by this PC.\nModel identification: N/A\nElectrical readings: N/A");
        if (selectedComponent_ == QStringLiteral("Cooling"))
            return QStringLiteral("GPU fan: %1\nCPU fan RPM: N/A\n\nThe fan animation is illustrative; only the percentage above is a hardware reading.")
                .arg(value(gpuFanAvailable(), snapshot_.gpuFanPercent, QStringLiteral(" %")));
        return QStringLiteral("Select a component in the 3D model to inspect its available readings.");
    }

public slots:
    void refresh() {
        ct::telemetry::SharedSnapshot current{};
        const bool ok = reader_.read(current);
        if (ok) snapshot_ = current;
        connected_ = ok;
        emit statsChanged();
        emit detailsChanged();
    }

    void selectComponent(const QString& component) {
        if (component.isEmpty() || selectedComponent_ == component) return;
        selectedComponent_ = component;
        emit selectionChanged();
        emit detailsChanged();
    }

signals:
    void statsChanged();
    void selectionChanged();
    void detailsChanged();

private:
    static QString text(const wchar_t* value) {
        if (!value || !*value) return QStringLiteral("N/A");
        return QString::fromWCharArray(value);
    }

    ct::telemetry::Reader reader_;
    ct::telemetry::SharedSnapshot snapshot_{};
    bool connected_ = false;
    QString selectedComponent_ = QStringLiteral("CPU");
};

} // namespace ct::viewer
