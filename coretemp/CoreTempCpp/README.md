# Core Temp (C++17)

Een pc-monitor voor Windows, volledig in C++ geschreven: temperatuur, belasting, frequentie en vermogen
van CPU en GPU, geheugen, schijven, netwerk, plus een systeemcleaner, een optimizer en een procesbeheerder.
De hele interface wordt door het programma zelf getekend ("glas"-look, 11 thema's).

* CPU: AMD (Zen, via PawnIO/WinRing0), Intel (per kern, via PawnIO/WinRing0), anders de ACPI-thermische zones
* GPU: NVIDIA (NVML), AMD (ADL, best effort), Intel/AMD iGPU (belasting en VRAM via Windows-tellers)
* Schijven: NVMe- en SATA-temperatuur (SMART), volumes, lees/schrijfsnelheid, netwerk
* Temperatuuralarm (gemiddelde van de laatste 5 metingen), CSV-logging, instellingen die bewaard blijven

## Vereiste 1: 1. UML diagram of the entire planned project

Klassendiagram (Mermaid, wordt door GitHub getekend). `*--` = samenstelling (bezit), `o--` = gebruikt/deelt,
`<|--` = overerving.

```mermaid
classDiagram
    direction LR

    class Monitor {
        <<abstract>>
        -wstring name_
        +init(exeDir)* void
        +sample()* void
        +resetMinMax() void
        +setIntervalMs(ms) void
        +name() wstring&
    }
    Monitor <|-- CpuMonitor
    Monitor <|-- GpuMonitor
    Monitor <|-- StorageMonitor
    Monitor <|-- SystemMonitor

    class MonitorHub {
        +initAll(exeDir)
        +sampleAll()
        +resetAll()
        +setIntervalAll(ms)
        +cpu() CpuMonitor&
        +gpu() GpuMonitor&
    }
    MonitorHub "1" *-- "4" Monitor : unique_ptr
    MonitorHub *-- SmbiosInfo

    class TemperatureSource {
        <<abstract>>
        +read(readings)* void
        +description()* wstring
        +sensorCount() size_t
        +tjMax() int
    }
    TemperatureSource <|-- AmdTctlSource
    TemperatureSource <|-- IntelDtsSource
    TemperatureSource <|-- AcpiThermalSource
    CpuMonitor *-- TemperatureSource : unique_ptr
    CpuMonitor o-- IMsrReader : shared_ptr
    CpuMonitor o-- TemperatureReading

    class IMsrReader { <<interface>> +readMsr()* bool }
    class ISmnReader { <<interface>> +readSmn()* bool }
    IMsrReader <|.. PawnIoModule
    ISmnReader <|.. PawnIoModule
    IMsrReader <|.. WinRing0
    ISmnReader <|.. WinRing0
    AmdTctlSource o-- ISmnReader
    IntelDtsSource o-- IMsrReader
    PawnIoModule ..> HardwareException : throws
    WinRing0 ..> HardwareException : throws

    class GpuBackend {
        <<abstract>>
        +init(stats)* bool
        +sample(stats)* void
        +isAuthoritative()* bool
        +create(stats)$ unique_ptr
    }
    GpuBackend <|-- NvmlBackend
    GpuBackend <|-- AdlBackend
    GpuMonitor *-- GpuBackend : unique_ptr
    GpuMonitor *-- GpuStats
    GpuMonitor *-- PdhQuery
    GpuStats *-- MinMaxTracker~double~

    class TemperatureReading {
        -double current_
        -bool valid_
        +update(celsius)
        +invalidate()
    }
    TemperatureReading *-- MinMaxTracker~double~

    class SystemCleaner {
        +startScan() bool
        +startClean() bool
        +busy() bool
        +takeFinished(job) bool
        -thread worker_
        -mutex mutex_
    }
    class ProcessManager { +topByMemory(n)$ vector~ProcessInfo~ }
    ProcessManager ..> ProcessInfo

    class ThermalGuard { +update(celsius) Event }
    ThermalGuard *-- HistoryBuffer~double~
    class CsvLogger { +start(path) +onSnapshot(s) }
    class SensorSnapshot
    SensorSnapshot *-- TemperatureReading

    class SensorBus { <<QObject>> +publish(s) ; signal snapshotReady ; signal thermalAlert }
    class CsvLoggerQt { <<QObject>> slot onSnapshot }
    class AlertRelay { <<QObject>> slot onAlert }
    SensorBus *-- ThermalGuard
    SensorBus *-- CsvLoggerQt : Qt parent/child
    SensorBus *-- AlertRelay : Qt parent/child
    CsvLoggerQt *-- CsvLogger

    class Settings { -uint8_t theme_ +setTheme(t) Settings& +load() +save() }
    class Theme { +all()$ array~Theme~ }
    class GlassRenderer { +drawCell() +ensureBackground() +setTheme() }
    GlassRenderer *-- Surface
    GlassRenderer ..> Theme

    class MainWindow {
        +run(showCmd) int
        -tick()
        -onCommand(id)
    }
    MainWindow *-- MonitorHub
    MainWindow *-- SystemCleaner
    MainWindow *-- GlassRenderer
    MainWindow *-- Settings
    MainWindow o-- SensorBus
    MainWindow ..> ProcessManager
```

Hoe het samenwerkt: `main()` maakt één `MainWindow`. Die bezit een `MonitorHub`; één timer roept
`monitors.sampleAll()` aan (polymorfisme), de `update*()`-functies schrijven de waarden in de tekstcellen,
`GlassRenderer` tekent alles. Na elke meetronde gaat een `SensorSnapshot` naar de `SensorBus` (Qt-signalen),
waaraan de CSV-logger en het temperatuuralarm hangen.

## Vereiste 20: 20. working build manual as readme on GitHub (project must be possible to build from scratch on a clean PC)

### Wat heb je nodig (schone Windows 10/11 x64-pc)

1. **Qt 6** met de **MinGW 64-bit** kit en **Qt Creator** (https://www.qt.io/download-qt-installer, kies bij "Qt 6.x" de component
   *MinGW 64-bit*, en onder "Developer and Designer Tools" *MinGW 64-bit toolchain*). Dit bevat ook `g++`, `windres` en CMake.
2. **PawnIO** (de ondertekende driver die toegang geeft tot de CPU-registers): installeer het van https://pawnio.eu.
3. Het modulebestand voor jouw processor, naast de exe:
   * AMD: `AMDFamily17.bin` (zit al in deze repository en wordt automatisch gekopieerd)
   * Intel: `IntelMSR.bin` uit de releases van PawnIO.Modules (leg het naast `coretemp.exe`)

Zonder PawnIO werkt het programma nog steeds: het valt terug op de ACPI-temperatuur en toont de reden in de statusregel.

### Bouwen met Qt Creator (aanbevolen)

1. `git clone <deze repository>`
2. Qt Creator → *File → Open File or Project…* → kies **`CoreTemp.pro`**.
3. Kies de kit **Desktop Qt 6.x MinGW 64-bit** en klik op *Configure Project*.
4. Bouw met **Ctrl+B** (Release aanbevolen). De exe staat in `<build-map>/bin/coretemp.exe`, met `AMDFamily17.bin` ernaast.
5. Start `coretemp.exe` als administrator (rechtsklik → *Als administrator uitvoeren*; het manifest vraagt dit ook zelf). Wil je rechtstreeks
   vanuit Qt Creator starten, start dan Qt Creator zelf als administrator, anders geeft Windows foutcode 740.
6. Op een andere pc: voer `windeployqt coretemp.exe` uit (in de Qt MinGW-opdrachtprompt) en kopieer de map mee; er is enkel `Qt6Core.dll` nodig.

### Bouwen zonder Qt (één statisch exe, geen DLL's nodig)

* Met **CMake**: `cmake -S . -B build -G "MinGW Makefiles" -DCORETEMP_USE_QT=OFF` en daarna `cmake --build build`.
* Of dubbelklik **`build.bat`** (MinGW-w64 `g++` en `windres` moeten in het PATH staan).

Zonder Qt zit het alarm en de logging in `MainWindow` zelf (de `#ifndef CORETEMP_WITH_QT`-takken) en doet het programma hetzelfde.

### De unit tests uitvoeren

* Qt Creator: het deelproject **tests** bouwen en starten (console, exitcode 0 = alles geslaagd).
* CMake: `ctest --test-dir build --output-on-failure`.
* Het testplan staat in [`docs/TESTPLAN.md`](docs/TESTPLAN.md).

### Bestanden en instellingen

* `coretemp.ini` (naast de exe, anders in `%APPDATA%\CoreTemp`): thema, verversingssnelheid, energieprofiel, altijd-bovenaan, alarmgrens (`AlertCelsius`, standaard 85).
* `coretemp_log.csv`: ontstaat wanneer je *Tools → CSV logging* aanzet.

## Vereiste 54: 54. solve bug ticket (with pull request or commit message issue link and issue branch)

> **NOG IN TE VULLEN DOOR DE STUDENT** — link naar het opgeloste issue, de issue-branch en de pull request / commit met "Fixes #nr".

* Project: _…_
* Issue: _https://github.com/…/issues/…_
* Branch: _issue-…_
* Pull request of commit: _https://github.com/…_

## Vereiste 55: 55. report a bug ticket on another project

> **NOG IN TE VULLEN DOOR DE STUDENT** — link naar het gemelde bugticket op een ander project.

* Project: _…_
* Bugticket: _https://github.com/…/issues/…_

## Waar staat welke vereiste in de code?

Elke vereiste staat in de code aangeduid met `Vereiste N: N. <omschrijving>` en een uitleg (zoek met Ctrl+F).

| Vereiste | Voorbeeld van een plaats |
|---|---|
| 2 abstractie | `src/HardwareAccess.h` (IMsrReader / ISmnReader) |
| 3 inkapseling | `src/TemperatureReading.h` |
| 4 overerving | `src/CpuMonitor.h`, `src/HardwareAccess.h` |
| 5, 27 polymorfisme | `src/MonitorHub.cpp` (`sampleAll`), bewezen in `tests/tests.cpp` (T08) |
| 6 samenstelling | `src/MonitorHub.h` |
| 7, 8, 9 basisklasse, abstract, virtueel | `src/Monitor.h`, `src/TemperatureSource.h` |
| 13 include guards | `src/Monitor.h` (en alle andere headers) |
| 21–26 constructors, destructors | `TemperatureReading`, `Monitor`, `ProcessInfo`, `Settings`, `HistoryBuffer` |
| 28 this | `src/Settings.cpp` (setters geven `*this` terug), `MainWindow::run` |
| 29–35 | `TemperatureReading.cpp`, `SystemCleaner.h`, `Gfx.h`, `MinMaxTracker.h`, `TemperatureReading.h` |
| 36 namespace | `src/Config.h` |
| 37 uint8_t | `Settings.h`, `GpuStats.h`, `ControlMeta.h` |
| 38, 39 const-referenties | `GlassRenderer.cpp`, `MainWindowUpdate.cpp`, `Monitor.h`, `CpuMonitor.h`, `GpuMonitor.h` |
| 40 slimme pointers | `src/CpuMonitor.h` (unique_ptr + shared_ptr) |
| 41, 42 new / delete | `HistoryBuffer.h`, `MonitorHub.cpp`, `MainWindow.cpp` (Qt-kinderen) |
| 43 call-by-reference | `PdhQuery.h`, `ProcessManager.cpp` (move) |
| 44, 45, 46 string, container, nullptr | `StringUtil.h`, `MonitorHub.h` |
| 47 bestanden | `CsvLogger.cpp`, `WinUtil.cpp` |
| 48 excepties | `HardwareAccess.h`, `MainWindow.cpp` |
| 49 lambda | `ProcessManager.cpp`, `SystemCleaner.cpp` |
| 50 threads | `src/SystemCleaner.h` |
| 51, 52 Qt-klasse, signalen/slots | `src/QtBridge.h`, `MainWindow.cpp` |
| 53 tests | `tests/`, `docs/TESTPLAN.md` |
| 56 GUI | `src/MainWindow.h` |
| 58 externe bibliotheek | `HardwareAccess.h` (PawnIO), `GpuBackend.h` (NVML) |
| 59 hardwarecommunicatie | `src/TemperatureSource.h` |
| 60 extra | `src/GlassRenderer.h` (eigen glas-renderer, 11 thema's) |
