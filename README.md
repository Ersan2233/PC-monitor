# CoreTempCpp — Windows PC Hardware Monitor + Qt Quick 3D Viewer

Een C++17 Windows-desktopapplicatie die CPU-, GPU-, RAM-, opslag-, netwerk- en systeeminformatie toont. De bestaande Win32-monitor blijft het hoofdprogramma. De Qt Quick 3D-viewer is een tweede uitvoerbaar bestand dat live telemetrie van de monitor ontvangt via een benoemde Windows shared-memory-verbinding.

## Projectstructuur

```
CoreTempCpp/
├── CMakeLists.txt            build-definitie (monitor, 3D-viewer, tests)
├── README.md                 dit document
├── docs/                     TESTPLAN.md, TROUBLESHOOTING.md
├── resources/                coretemp.rc, coretemp.manifest, AMDFamily17.bin
├── scripts/build.bat         build + tests in één keer (Windows)
├── tests/                    unit tests (RingBuffer, CSV-logger)
└── src/
    ├── shared/               code die monitor én viewer gebruiken
    │   ├── PcTelemetryShared.h   telemetrie-structuur + shared-memory publisher/reader
    │   └── TelemetryLogging.h    begrensde geschiedenisbuffer + asynchrone CSV-logger
    ├── monitor/              coretemp.exe (native Win32-dashboard)
    │   ├── WinMain.cpp           entry point (enkele regels)
    │   ├── core/                 constanten, strings, RAII-handles, instellingen, PDH, COM
    │   ├── hardware/
    │   │   ├── drivers/          PawnIO / WinRing0 achter de interfaces IMsrReader/ISmnReader
    │   │   ├── cpu/              CpuMonitor (topologie, temperatuur, load, frequentie, vermogen)
    │   │   ├── gpu/              GpuMonitor + NVML- en ADL-backend
    │   │   ├── storage/          volumes, NVMe/SATA SMART
    │   │   └── board/            SMBIOS (bord, BIOS, geheugenmodules)
    │   ├── system/               RAM/netwerk/OS, cleaner, procesbeheer
    │   └── ui/                   glass-renderer, thema's, MainWindow (.h + 6 .cpp per taak)
    └── viewer/               coretemp3d_viewer.exe (Qt Quick 3D)
        ├── main.cpp              entry point
        ├── Pc3DViewerWindow.h/.cpp   viewervenster
        ├── PcStatsBridge.h       eigen QObject-bridge (properties, slots, signals voor QML)
        ├── ProceduralMeshes.h    eigen fan-/ring-/rotor-/slanggeometrie
        └── qml/PcCase3D.qml      3D-scène, componentselectie en inspector
```

De monitor was oorspronkelijk één bestand van ruim 4000 regels (`coretemp.cpp`). Dat is opgesplitst in kleine modules (elk minder dan ±460 regels) per laag: `core` kent niets van hardware, `hardware` en `system` kennen geen UI, en alleen `ui/MainWindow` bindt alles samen. De `MainWindow`-implementatie is verdeeld per taak: `Startup`, `Layout`, `Theme`, `Sampling`, `Updates` en `Window`. Hardware-/systeemklassen zijn per klasse een eigen header met de implementatie in de klasse; `SmbiosInfo` en `MainWindow` hebben een echte `.h`/`.cpp`-scheiding.

Details van de bestanden: `AMDFamily17.bin` is het PawnIO-modulebestand dat de AMD SMN-sensorbackend gebruikt.

## Architectuur en UML

**Vereiste 1: UML diagram of the entire planned project**

Het diagram toont de hoofdklassen, hun verantwoordelijkheden en de koppeling tussen de monitor en de 3D-viewer. Legenda: `*--` samenstelling (het geheel bezit en verwijdert het deel), `-->` associatie (verwijst naar een object zonder het te bezitten), `..>` afhankelijkheid, `<|--` overerving, `<|..` implementeert een interface. In `PcStatsBridge` zijn `refresh` en `selectComponent` Qt-slots en zijn `statsChanged`, `selectionChanged` en `detailsChanged` Qt-signals. `unique_ptr`-leden zijn samenstelling met multipliciteit `0..1`; de ruwe pointers `msr_` en `smn_` zijn een associatie, omdat ze verwijzen naar drivers die `CpuMonitor` al bezit.

```mermaid
classDiagram
    direction LR

    class MainWindow {
      -Settings settings_
      -CpuMonitor cpu_
      -SmbiosInfo smbios_
      -GpuMonitor gpu_
      -StorageMonitor storage_
      -SystemMonitor system_
      -SystemCleaner cleaner_
      -GlassRenderer renderer_
      -Publisher telemetryPublisher_
      -RingBuffer telemetryHistory_
      -unique_ptr~CsvLogger~ telemetryLogger_
      -thread sampleThread_
      +run(showCmd) int
      -tick() void
      -publishTelemetry() void
    }
    class Settings {
      -int theme_
      -int refreshMs_
      -int powerPlan_
      -bool alwaysOnTop_
      +load() void
      +save() void
      +setRefreshMs(ms) void
    }
    class HandleCloser
    class Library {
      +load(path) bool
      +proc(name) function
      +reset() void
    }
    class PdhItem
    class PdhQuery {
      +open() bool
      +collect() bool
      +items(counter) vector
    }
    class ScopedAffinity
    class IMsrReader {
      <<abstract>>
      +readMsr(...)* bool
    }
    class ISmnReader {
      <<abstract>>
      +readSmn(...)* bool
    }
    class PawnIoModule
    class WinRing0
    class Identity
    class Temp
    class CpuMonitor {
      -unique_ptr~PawnIoModule~ pawn_
      -unique_ptr~WinRing0~ ring0_
      -IMsrReader* msr_
      -ISmnReader* smn_
      +init(exeDir) void
      +sample() void
    }
    class ComPtr
    class GpuStats
    class NvmlBackend
    class AdlBackend
    class GpuMonitor {
      -NvmlBackend nvml_
      -AdlBackend adl_
      +init() void
      +sample() void
    }
    class SmbiosInfo
    class SmartInParams
    class SmartOutParams
    class StorageDeviceDesc
    class Volume
    class Drive
    class StorageMonitor {
      +volumes() vector
      +drives() vector
      +sampleDriveTemps() void
    }
    class SystemStats
    class SystemMonitor {
      -PdhQuery query_
      +sample(refreshMs) void
    }
    class Report
    class SystemCleaner {
      +scan() void
      +clean() void
    }
    class ProcessRow
    class ProcessManager {
      +topByMemory(count) vector
      +terminate(pid) void
      +boost(pid) void
    }
    class Stop
    class Group
    class Surface
    class ControlMeta
    class Theme
    class GlassRenderer {
      +paintBackground(...) void
      +setTheme(index) void
    }
    class Field
    class TempTable
    class CpuUi
    class GpuUi
    class StorageUi
    class CleanerUi
    class OptimizerUi
    class ProcessUi
    class MonitorInfo
    class GdiDeleter
    class SharedSnapshot
    class Publisher {
      +open() bool
      +publish(snapshot) bool
      +close() void
    }
    class Reader {
      +read(snapshot) bool
      +close() void
    }
    class Sample
    class RingBuffer {
      -Sample* samples_
      -size_t capacity_
      +push(sample) void
      +snapshot() vector
    }
    class CsvLogger {
      -thread worker_
      +start() bool
      +enqueue(sample) void
      +stop() void
    }
    class Pc3DViewerWindow {
      -PcStatsBridge* statsBridge_
      -QQuickView* quickView_
      -QTimer* pollTimer_
    }
    class PcStatsBridge {
      <<QObject>>
      -Reader reader_
      -SharedSnapshot snapshot_
      +refresh() void
      +selectComponent(name) void
      +statsChanged() void
      +selectionChanged() void
      +detailsChanged() void
    }
    class QObject
    class QMainWindow
    class QQuick3DGeometry
    class QQuickView
    class QTimer
    class PcCase3D_QML
    class CaseFan120
    class FanFrameGeometry
    class FanBladeGeometry
    class FanRingGeometry
    class FanRotorGeometry
    class CurvedTubeGeometry

    IMsrReader <|.. PawnIoModule
    IMsrReader <|.. WinRing0
    ISmnReader <|.. PawnIoModule
    ISmnReader <|.. WinRing0
    MainWindow "1" *-- "1" Settings
    MainWindow "1" *-- "1" CpuMonitor
    MainWindow "1" *-- "1" SmbiosInfo
    MainWindow "1" *-- "1" GpuMonitor
    MainWindow "1" *-- "1" StorageMonitor
    MainWindow "1" *-- "1" SystemMonitor
    MainWindow "1" *-- "1" SystemCleaner
    MainWindow "1" *-- "1" GlassRenderer
    MainWindow "1" *-- "1" Publisher
    MainWindow "1" *-- "1" RingBuffer
    MainWindow "1" *-- "1" CpuUi
    MainWindow "1" *-- "1" GpuUi
    MainWindow "1" *-- "1" StorageUi
    MainWindow "1" *-- "1" CleanerUi
    MainWindow "1" *-- "1" OptimizerUi
    MainWindow "1" *-- "1" ProcessUi
    MainWindow "1" *-- "0..1" CsvLogger
    MainWindow ..> ProcessManager
    MainWindow ..> Sample
    MainWindow "1" *-- "0..*" MonitorInfo
    MainWindow ..> GdiDeleter
    CpuMonitor "1" *-- "2" PdhQuery
    CpuMonitor "1" *-- "0..*" Temp
    CpuMonitor "1" *-- "1" Identity
    CpuMonitor --> "0..1" IMsrReader
    CpuMonitor --> "0..1" ISmnReader
    CpuMonitor "1" *-- "0..1" PawnIoModule
    CpuMonitor "1" *-- "0..1" WinRing0
    CpuMonitor ..> ScopedAffinity
    PawnIoModule "1" *-- "1" Library
    WinRing0 "1" *-- "1" Library
    GpuMonitor "1" *-- "1" NvmlBackend
    GpuMonitor "1" *-- "1" AdlBackend
    GpuMonitor "1" *-- "1" GpuStats
    GpuMonitor "1" *-- "1" PdhQuery
    NvmlBackend "1" *-- "1" Library
    AdlBackend "1" *-- "1" Library
    GpuMonitor ..> ComPtr
    SystemMonitor "1" *-- "1" PdhQuery
    PdhQuery ..> PdhItem
    SystemMonitor "1" *-- "1" SystemStats
    StorageMonitor "1" *-- "0..*" Volume
    StorageMonitor "1" *-- "0..*" Drive
    StorageMonitor ..> SmartInParams
    StorageMonitor ..> SmartOutParams
    StorageMonitor ..> StorageDeviceDesc
    Drive ..> HandleCloser
    SystemCleaner "1" *-- "1" Report
    ProcessManager ..> ProcessRow
    GlassRenderer "1" *-- "1" Surface
    GlassRenderer "1" *-- "0..*" Group
    GlassRenderer ..> Theme
    GlassRenderer ..> ControlMeta
    GlassRenderer ..> Stop
    RingBuffer "1" *-- "0..*" Sample
    CpuUi "1" *-- "1" TempTable
    GpuUi "1" *-- "1" TempTable
    TempTable "1" *-- "1..*" Field
    CpuUi "1" *-- "1..*" Field
    GpuUi "1" *-- "1..*" Field
    StorageUi "1" *-- "1..*" Field
    CleanerUi "1" *-- "1..*" Field
    OptimizerUi "1" *-- "1..*" Field
    ProcessUi "1" *-- "1..*" Field
    CsvLogger "1" *-- "0..*" Sample
    Publisher --> "0..1" SharedSnapshot
    Reader --> "0..1" SharedSnapshot
    QMainWindow <|-- Pc3DViewerWindow
    QObject <|-- PcStatsBridge
    QQuick3DGeometry <|-- FanFrameGeometry
    QQuick3DGeometry <|-- FanBladeGeometry
    QQuick3DGeometry <|-- FanRingGeometry
    QQuick3DGeometry <|-- FanRotorGeometry
    QQuick3DGeometry <|-- CurvedTubeGeometry
    Pc3DViewerWindow "1" *-- "1" PcStatsBridge
    Pc3DViewerWindow "1" *-- "1" QQuickView
    Pc3DViewerWindow "1" *-- "1" QTimer
    QQuickView ..> PcCase3D_QML
    PcStatsBridge "1" *-- "1" Reader
    PcStatsBridge "1" *-- "1" SharedSnapshot
    PcCase3D_QML ..> PcStatsBridge
    PcCase3D_QML "1" *-- "*" CaseFan120
    PcCase3D_QML ..> CurvedTubeGeometry
    CaseFan120 ..> FanFrameGeometry
    CaseFan120 ..> FanRingGeometry
    CaseFan120 ..> FanRotorGeometry
    Pc3DViewerWindow ..> FanFrameGeometry
    Pc3DViewerWindow ..> FanBladeGeometry
    Pc3DViewerWindow ..> FanRingGeometry
    Pc3DViewerWindow ..> FanRotorGeometry
    Pc3DViewerWindow ..> CurvedTubeGeometry
```

### Live data flow

1. `coretemp.exe` samples the existing CPU, GPU, memory, SMBIOS and storage backends.
2. `MainWindow::publishTelemetry()` creates one `SharedSnapshot` and publishes it to a named Windows shared-memory mapping.
3. `coretemp3d_viewer.exe` reads the mapping through `PcStatsBridge` every 250 ms. The dashboard sensor queries run on a background worker; the Win32 UI thread only applies the completed snapshot, so moving/resizing the window is not blocked by slow sensor backends.
4. `PcCase3D.qml` changes the thermal lighting and displays details for the selected component.
5. The viewer does not invent sensor readings. A sensor that is unavailable is displayed as `N/A`.

The 3D viewer is a companion process, not a second copy of the hardware-monitoring backend. Start `coretemp.exe` first, then select **Tools → Open 3D Gaming PC Viewer**.

## Vereistenmatrix (1–60)

De opdrachtfiche vraagt voor gewone vereisten de exacte `Vereiste X: ...`-commentaartekst met een concrete uitleg in de broncode. De vier groen gemarkeerde vereisten staan in deze README. De rood gemarkeerde punten hoeven volgens de fiche niet als codecommentaar te worden aangeduid, maar blijven wel beoordelingspunten.

| Nr. | Vereiste / bewijs | Status |
|---:|---|---|
| 1 | UML-diagram van het volledige geplande project — dit diagram in deze README. | README |
| 2 | Abstractie via `IMsrReader` / `ISmnReader`: `CpuMonitor` is niet afhankelijk van één driver. | Code |
| 3 | Encapsulation via private `Settings`-leden en gevalideerde getters/setters. | Code |
| 4 | Overerving: `PawnIoModule` en `WinRing0` implementeren de reader-interfaces. | Code |
| 5 | Polymorfisme: virtuele reader-functies worden via base-interface pointers aangeroepen. | Code |
| 6 | Object composition: `CpuMonitor` gebruikt sensor-backends; `MainWindow` beheert de monitorobjecten. | Code |
| 7 | Base class: `IMsrReader` en `ISmnReader`. | Code |
| 8 | Abstracte base classes: beide reader-interfaces bevatten pure virtual functies. | Code |
| 9 | Virtual function: `readMsr` en `readSmn` worden virtueel gedeclareerd en overschreven. | Code |
| 10 | Geen OOP-fouten. | Rood: geen structurele OOP-fout bekend uit de bronreview; volledige runtime-test blijft nodig |
| 11 | Clean main / entry point. | Rood: `main.cpp` doet alleen QApplication-start, maakt het viewer-venster en start de event loop; het native WinMain doet enkel de hoofdapp opstarten |
| 12 | Geen globale mutable state; statics waar nuttig. | Rood: geen mutable globale applicatiestate gevonden; compile-time constants en een static member voor de Win32 callback worden gebruikt |
| 13 | Header-protecties via `#pragma once`. | Code |
| 14 | Onderhoudbaarheid, consistente stijl, namen en commentaar. | Rood: consistente namen en toelichting; het oorspronkelijke bestand van 4240 regels is opgesplitst in kleine modules per laag (`core`, `hardware`, `system`, `ui`) |
| 15 | Separate header files. | Rood: elke klasse of klassengroep heeft een eigen header in `src/monitor/...`, `src/shared` en `src/viewer`; elke header compileert afzonderlijk |
| 16 | Volledig project compileert en crasht niet. | Bouwen via CMake/Qt Creator: beide targets (`coretemp` en `coretemp3d_viewer`) moeten bouwen en starten. Resultaat van de laatste build: zie `docs/TESTPLAN.md` |
| 17 | Volledig werkend project. | Nog volledige Windows-/hardwarepraktijktest uitvoeren: sensoren, 3D-viewer, logging en langere stabiliteit |
| 18 | Voldoende Git-commits, ongeveer wekelijks. | GitHub-geschiedenis moet nog worden opgebouwd; geen historische commits verzinnen |
| 19 | Correcte bestanden op GitHub. | Na upload controleren; gebruik de `.gitignore` in dit project |
| 20 | Werkende buildhandleiding op GitHub voor een schone pc. | README/buildhandleiding staat hieronder; moet op een tweede Windows-pc geverifieerd worden |
| 21 | Minstens twee default constructors: `Sample()` en `RingBuffer()`. | Code |
| 22 | Minstens twee parameterized constructors: `Sample(...)`, `RingBuffer(size)` en `CsvLogger(path)`. | Code |
| 23 | Minstens twee copy constructors: `Sample(const Sample&)` en `RingBuffer(const RingBuffer&)`. | Code |
| 24 | Minstens twee destructors: `Sample`, `RingBuffer` en `CsvLogger`. | Code |
| 25 | Member initialization in constructor initializer lists. | Code |
| 26 | Constructor forwarding: delegating `RingBuffer()` en forwarding constructor van `CsvLogger`. | Code |
| 27 | Bewezen dynamisch polymorfisme via reader-interface calls. | Code |
| 28 | Nuttig `this`: `CsvLogger::setError` gebruikt `this->error_` omdat de parameter dezelfde naam heeft. | Code |
| 29 | Nuttige memberfunctie: onder meer `RingBuffer::push()` en `snapshot()`. | Code |
| 30 | Default values in function definitions/declarations, bijvoorbeeld optionele control-ID's en control-kind. | Code |
| 31 | Nuttige membervariabelen in `Sample`, `RingBuffer` en `CsvLogger`. | Code |
| 32 | Getters en setters in `Settings`; wijzigingen worden gevalideerd en opgeslagen. | Code |
| 33 | `ct::telemetry::sameReadings` is expliciet `inline` in een header die door de applicatie en de test-target wordt gebruikt; dit voorkomt ODR-meervoudige-definitieproblemen. | Code |
| 34 | Templatefunctie `str::arg` en forwarding constructor van `CsvLogger`. | Code |
| 35 | Friend-functie `sameReadings` vergelijkt private sensordata en wordt gebruikt voor duplicate suppression. | Code |
| 36 | Eigen namespaces zoals `ct`, `ct::str` en `ct::telemetry`. | Code |
| 37 | Compacte `uint8_t`-availability flags en byte-georiënteerde `UCHAR`-buffers. | Code |
| 38 | Const-referentievariabelen voor read-only monitor snapshots in `publishTelemetry`. | Code |
| 39 | Const-reference parameters voor strings, sensorstructuren en read-only invoer. | Code |
| 40 | `std::unique_ptr`-gebaseerde RAII owners en de eigen COM `ComPtr`. | Code |
| 41 | Dynamische allocatie via `new Sample[capacity]` in de geschiedenisbuffer. | Code |
| 42 | Bijbehorende vrijgave via `delete[]` in de `RingBuffer`-destructor. | Code |
| 43 | Moderne referenties in `RingBuffer::push(const Sample&)`, `swap(RingBuffer&)` en de publisher. | Code |
| 44 | `std::string` en `std::wstring` voor paden, sensornamen, foutmeldingen en UI-tekst. | Code |
| 45 | Eigen `RingBuffer` en STL-containers zoals `std::vector` en `std::deque`. | Code |
| 46 | `nullptr` voor lege/ongeldige Win32-handle owners en optionele resources. | Code |
| 47 | Moderne C++ file-I/O via `std::ofstream` voor CSV-telemetrie. | Code |
| 48 | Exception handling rond logger-start, bestandsschrijven en filesystem-acties. | Code |
| 49 | Lambdas voor callbacks, filters en de CSV-worker. | Code |
| 50 | `std::thread`, mutexen en condition variable voor asynchroon CSV-loggen. | Code |
| 51 | Zelfgemaakte Qt-klasse `PcStatsBridge : QObject`. | Code |
| 52 | Qt signals/slots: `QTimer::timeout` roept `refresh()` aan; signals informeren QML. | Code |
| 53 | Unit tests voor RingBuffer en CSV-logger, plus `docs/TESTPLAN.md`. | Code + tests |
| 54 | Bug oplossen in een GitHub-issue-branch met PR/commit die de issue linkt. | Nog te doen op GitHub |
| 55 | Bug melden bij een ander project. | Nog te doen op GitHub; vereist een echte reproduceerbare bugmelding |
| 56 | Betekenisvolle multi-page Win32-GUI plus interactieve 3D-componentviewer. | Code |
| 57 | Qt Quick 3D-engine en eigen `QQuick3DGeometry` meshes voor fans en buizen. | Code |
| 58 | Niet-triviale externe libraries/API's buiten Qt: PawnIO, NVML en AMD ADL. | Code |
| 59 | Hardwarecommunicatie via PawnIO MSR/SMN-drivercalls en Windows storage device I/O. | Code |
| 60 | Extra: live selecteerbare 3D-PC-inspector plus asynchrone CSV-telemetriegeschiedenis. | Code |

## Bouwen op een schone Windows-pc

**Vereiste 20: working build manual as readme on GitHub (project must be possible to build from scratch on a clean PC)**

### Benodigdheden

1. Windows 10 of Windows 11, 64-bit.
2. CMake 3.21 of nieuwer.
3. Een C++17 Windows-toolchain: Visual Studio 2022 (Desktop development with C++) of een MinGW-w64 kit die bij de gekozen Qt-installatie past.
4. Qt 6.4 of nieuwer met de modules **Widgets**, **QML**, **Quick** en **Quick 3D**. Quick 3D is verplicht voor de volledige opdrachtbuild; CMake stopt met een duidelijke fout als de module ontbreekt. `QQuickView` is een klasse uit Qt Quick, geen aparte module. Gebruik Qt Creator met dezelfde compiler-kit.
5. Voor volledige hardwaretelemetrie: de juiste GPU-driver en, waar CPU-registermetingen nodig zijn, de PawnIO-runtime/driver.

### Build met Qt Creator

1. Pak de volledige repository uit.
2. Start Qt Creator en kies **File → Open File or Project**.
3. Open `CMakeLists.txt` in de projectroot.
4. Selecteer een 64-bit Windows-kit die overeenkomt met de Qt 6-installatie.
5. Laat CMake configureren en controleer dat `Qt6_DIR`/`CMAKE_PREFIX_PATH` naar die Qt-installatie wijst.
6. Build de targets `coretemp` en `coretemp3d_viewer` (plus `coretemp_telemetry_tests`).
7. Run `ctest` of voer `coretemp_telemetry_tests.exe` uit om de loggingtests te controleren.

### Build via Developer Command Prompt / terminal

Pas het Qt-pad en eventueel de generator aan aan je eigen installatie. Gebruik niet een MSVC-compiler met een MinGW-Qt-kit of omgekeerd.

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Voor MinGW vervang je het Qt-pad door de juiste `.../mingw_64` map en gebruik je de bijbehorende MinGW-kit/generator.

Qt Quick 3D is verplicht: als deze module ontbreekt, stopt CMake tijdens configureren. Zo krijg je geen schijnbaar geslaagde build met een ontbrekende `coretemp3d_viewer.exe`.

Alleen de native monitor bouwen (zonder Qt) kan met `-DCORETEMP_BUILD_VIEWER=OFF`; de standaardwaarde is `ON` omdat de 3D-viewer verplicht is. Op Windows kan ook `scripts\build.bat` worden gebruikt: dat configureert, bouwt en voert de tests uit.

### Qt runtime deployment

CMake bouwt `coretemp.exe` en `coretemp3d_viewer.exe` standaard samen in `build/bin`. Wanneer `windeployqt` uit dezelfde Qt-kit beschikbaar is, voert CMake na het bouwen van de viewer automatisch deployment uit van Qt-DLL's, platformplugins en Qt Quick 3D/QML-afhankelijkheden. Stel zo nodig `QTDIR` of `CMAKE_PREFIX_PATH` in naar de gebruikte Qt-kit.

Als CMake meldt dat `windeployqt` niet werd gevonden, open dan de Qt-kit terminal en voer handmatig uit vanuit de projectmap:

```powershell
windeployqt --compiler-runtime --no-translations --qmldir src/viewer/qml .\build\bin\coretemp3d_viewer.exe
```

De hoofdmonitor controleert nu afzonderlijk of `coretemp3d_viewer.exe` ontbreekt of dat Windows de viewer niet kan starten door een ontbrekende DLL/plugin. Beide uitvoerbare bestanden moeten in `build/bin` staan.

### Starten en hardwareafhankelijkheden

1. Start `coretemp.exe` eerst; op sommige systemen zijn administratorrechten nodig voor bepaalde sensor-backends.
2. Open **Tools → Open 3D Gaming PC Viewer**.
3. Klik op CPU, GPU, RAM, motherboard, storage, PSU of cooling in de 3D-scène om beschikbare details te bekijken.
4. Gebruik **Tools → Start CSV Telemetry Logging** om een CSV-bestand in `%LOCALAPPDATA%\CoreTempCpp\telemetry.csv` te schrijven.

`AMDFamily17.bin` is opgenomen voor de AMD SMN-module. `IntelMSR.bin` en de optionele legacy `WinRing0x64.dll` zijn niet opgenomen. GPU-telemetrie via NVML/ADL is afhankelijk van de geïnstalleerde videodriver. Niet beschikbare sensoren verschijnen als `N/A`; PSU-temperatuur/-vermogen worden niet verzonnen als er geen uitleesbare sensor aanwezig is.

Controleer vóór publieke herverdeling de voorwaarden/licentie van meegeleverde externe driver-/modulebestanden en libraries. Neem geen persoonlijke logs, API-sleutels of lokale buildbestanden op in de repository.

## Tests

Automatische testbron: `tests/telemetry_logging_tests.cpp`. De tests draaien via CTest en zijn ook zonder fouten uitgevoerd met AddressSanitizer en UndefinedBehaviorSanitizer (GCC, C++17). Ze vervangen de Windows-/Qt-integratietests hieronder niet.

```powershell
ctest --test-dir build -C Release --output-on-failure
```

De tests controleren o.a. default-waarden en sensorbeschikbaarheid, duplicate suppression, wraparound en oldest-first snapshots, deep-copy en copy assignment, afwijzing van capaciteit nul, idempotent starten en herstarten van de logger, foutafhandeling bij ongeldige paden en asynchroon CSV-schrijven inclusief lege velden voor niet-beschikbare sensoren. Deze automatische tests zijn in de ontwikkelomgeving uitgevoerd en geslaagd. De volledige Windows/Qt-applicatie en de hardwarepraktijktests moeten nog op een Windows-pc met de passende Qt-kit worden gebouwd en uitgevoerd. Zie `docs/TESTPLAN.md` voor de controlelijst.

## Repository-indeling

Deze map is de repository-root. De `.gitignore` sluit buildmappen en lokale IDE-instellingen uit. Er staat bewust maar één markdown-bestand in de root (deze README); aanvullende documentatie staat in `docs/`.
