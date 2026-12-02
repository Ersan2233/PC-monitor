Core Temp – C++17 system monitor
Een native Windows-desktopapplicatie die CPU-, GPU-, RAM-, opslag-, netwerk- en procesinformatie verzamelt. De interface bevat afzonderlijke pagina's voor Dashboard, System Cleaner, System Optimizer, Process Manager en een interactieve OpenGL 3D PC Model-viewer.
> \*\*Projectstatus:\*\* de hoofdinterface blijft een native Win32/GDI-applicatie in C++17. Qt 6 Core wordt gebruikt voor een eigen `QtRefreshController`-klasse met `QTimer` en signals/slots. De interactieve PC-viewer gebruikt OpenGL 1.1 via Windows WGL. Een aparte C++-workerthread schrijft optioneel telemetrie naar CSV.
Functies
CPU-identificatie, logische/ fysieke cores, belasting, frequenties en beschikbare temperatuursensoren.
GPU-identificatie en, afhankelijk van fabrikant en driver, temperatuur, belasting, klokken, vermogen, fan, VRAM en PCIe-gegevens.
RAM-, commit-, disk-, netwerk-, uptime-, batterij- en OS-informatie.
Schijfvolumes en bestandsysteeminformatie; SMART-temperatuur/health-data waar de controller en Windows-driver dit ondersteunen.
Proceslijst met geheugenverbruik, plus expliciete gebruikersacties om processen te beëindigen of prioriteit te wijzigen.
Cleaner voor tijdelijke bestanden en de Prullenbak, met een bevestigingsvenster.
11 kleurthema's, een aangepaste GDI-glassrenderer en bewaarde instellingen.
Optionele CSV-telemetrie: CPU-belasting, het rollend CPU-gemiddelde en beschikbare GPU-belasting worden op een achtergrondthread gelogd.
Qt Core-verversingscontroller: `QTimer` triggert via signals/slots een veilige Win32-berichtmelding naar de UI-thread.
Interactieve OpenGL 3D PC Model-pagina: klik op CPU, GPU, RAM, opslag, moederbord, koeling of voeding om de bijbehorende actuele meetwaarden te bekijken; sleep ook op een component om het model te roteren en klik met rechts om de standaardweergave te herstellen. De viewer toont een tower-behuizing met getint glazen zijpaneel, ARGB-fans, triple-fan-GPU, vier DIMM-modules, AIO-radiator/slangen, M.2-opslag en een PSU-shroud. Camera-inertie en langzaam draaiende fans worden met een 60-Hz timer geanimeerd die alleen loopt zolang deze pagina zichtbaar is.
UML – architectuur van het project
Vereiste 1: UML diagram of the entire planned project
Uitleg: onderstaand klassendiagram geeft de belangrijkste zelfgemaakte klassen van het geplande project weer, hun verantwoordelijkheden en de compositie- en overervingsrelaties. Dit diagram beschrijft de eerder opgezette projectarchitectuur. De nieuwe PC3DView is bewust nog niet in het UML-diagram opgenomen; UML-bijwerking valt buiten deze wijzigingsronde.
```mermaid
classDiagram
    class MainWindow {
      +run(showCmd) int
      -tick()
      -onCommand(id)
      -updateCpu()
      -updateGpu()
      -updateStorage()
    }
    class Settings {
      +load()
      +save()
      +theme() int
      +refreshMs() int
      +setTheme(t)
      +setRefreshMs(ms)
    }
    class CpuMonitor {
      +init(exeDir)
      +sample()
      +identity() Identity
      +temps() vector
      -sampleTemperatures()
      -sampleLoadAndFrequency()
    }
    class IMsrReader {
      <<interface>>
      +readMsr(...)\* bool
    }
    class ISmnReader {
      <<interface>>
      +readSmn(...)\* bool
    }
    class PawnIoModule {
      +open(exeDir,moduleFile) bool
      +readMsr(...)
      +readSmn(...)
    }
    class WinRing0 {
      +open(exeDir) bool
      +readMsr(...)
      +readSmn(...)
    }
    class GpuMonitor {
      +init()
      +sample()
      +stats() GpuStats
    }
    class NvmlBackend {
      +init(stats) bool
      +sample(stats)
    }
    class AdlBackend {
      +init(stats) bool
      +sample(stats)
    }
    class StorageMonitor {
      +init()
      +sampleVolumes()
      +sampleDriveTemps()
    }
    class SystemMonitor {
      +init()
      +sample(refreshMs)
      +stats() SystemStats
    }
    class SystemCleaner {
      +scan()
      +clean()
      +trimWorkingSets()$ DWORD
      +flushDns()$ bool
    }
    class ProcessManager {
      +topByMemory(count)$ vector
      +terminate(pid)$ void
      +boost(pid)$ void
    }
    class PdhQuery {
      +open() bool
      +collect() bool
      +close()
    }
    class GlassRenderer {
      +paintBackground(...)
      +drawCell(...)
      +setTheme(theme)
    }
    class Surface {
      +create(...)
      +release()
    }
    class Library {
      +load(path) bool
      +reset()
    }

    MainWindow \*-- Settings
    MainWindow \*-- CpuMonitor
    MainWindow \*-- GpuMonitor
    MainWindow \*-- StorageMonitor
    MainWindow \*-- SystemMonitor
    MainWindow \*-- SystemCleaner
    MainWindow \*-- GlassRenderer
    CpuMonitor o-- IMsrReader : interface pointer
    CpuMonitor o-- ISmnReader : interface pointer
    IMsrReader <|.. PawnIoModule
    ISmnReader <|.. PawnIoModule
    IMsrReader <|.. WinRing0
    ISmnReader <|.. WinRing0
    GpuMonitor \*-- NvmlBackend
    GpuMonitor \*-- AdlBackend
    GpuMonitor \*-- PdhQuery
    SystemMonitor \*-- PdhQuery
    CpuMonitor \*-- PdhQuery
    GlassRenderer \*-- Surface
    NvmlBackend \*-- Library
    AdlBackend \*-- Library
```
Benodigdheden
Windows 10 of Windows 11, 64-bit.
C++17-compatibele compiler.
CMake 3.21 of hoger.
Qt 6.5 of hoger met de Core-component en een kit die overeenkomt met de compiler.
Voor MinGW: MinGW-w64 met `g++`, `mingw32-make` en `windres` in `PATH`.
Voor Visual Studio: Visual Studio 2022 of Build Tools met de C++-workload en Windows SDK, plus een bijpassende Qt/MSVC-kit. De Windows SDK/toolchain levert de OpenGL 1.1-linkbibliotheek `opengl32`.
De applicatie gebruikt Windows-systeemlibraries: `pdh`, `powrprof`, `gdi32`, `user32`, `dxgi`, `dxguid`, `psapi`, `shell32` en `opengl32` (OpenGL 1.1/WGL uit de Windows SDK).
Bouwen vanaf een schone Windows-pc
Vereiste 20: working build manual as readme on GitHub (project must be possible to build from scratch on a clean PC)
Uitleg: de onderstaande stappen beschrijven de vereiste compiler, buildtools, configuratiecommando's en startlocatie. De stappen moeten nog op een tweede, schone Windows-pc worden uitgevoerd om de handleiding definitief te valideren.
MinGW-w64
Installeer CMake, MinGW-w64 en Qt 6. Kies in de Qt Installer een Qt 6-kit die gebouwd is voor dezelfde MinGW-compiler die je gebruikt, en installeer minstens de Qt Core-component.
Controleer in een nieuwe terminal dat `cmake`, `g++`, `mingw32-make` en `windres` gevonden worden via `PATH`. Stel `QT\_PREFIX` in op de map van de gekozen Qt-kit, bijvoorbeeld:
```powershell
   $env:QT\_PREFIX = "C:\\Qt\\6.11.2\\mingw\_64"
   ```
Pas dit pad aan jouw eigen Qt-installatie aan.
Clone de GitHub-repository en open de projectmap:
```powershell
   git clone <URL-van-de-repository>
   cd CoreTempCpp
   ```
Configureer en bouw:
```powershell
   cmake -S . -B build -G "MinGW Makefiles" -DCMAKE\_BUILD\_TYPE=Release -DCMAKE\_PREFIX\_PATH="$env:QT\_PREFIX"
   cmake --build build --parallel
   ```
Deploy de Qt-runtimebestanden met de `windeployqt.exe` uit dezelfde Qt-kit:
```powershell
   \& "$env:QT\_PREFIX\\bin\\windeployqt.exe" --no-translations .\\build\\coretemp.exe
   ```
Start `build\\coretemp.exe` als administrator. CMake kopieert `AMDFamily17.bin` automatisch naast de executable.
Visual Studio 2022
Installeer een Qt 6 MSVC-kit die overeenkomt met de Visual Studio-toolchain. Configureer en bouw daarna:
```powershell
cmake -S . -B build-vs -G "Visual Studio 17 2022" -A x64 -DCMAKE\_PREFIX\_PATH="C:\\Qt\\6.11.2\\msvc2022\_64"
cmake --build build-vs --config Release
```
Voer `windeployqt --no-translations` uit op de gegenereerde `coretemp.exe` vanuit dezelfde Qt/MSVC-kit. Start de executable daarna als administrator. De exacte uitvoermap kan per Visual Studio-configuratie verschillen.
Hardware- en driververeisten
Het manifest vraagt administratorrechten omdat sommige hardware- en opslaggegevens verhoogde rechten vereisen.
Voor AMD CPU-temperatuurmeting probeert het programma PawnIO met `AMDFamily17.bin` te gebruiken; daarna wordt WinRing0 geprobeerd. Als geen hardwarebackend werkt, wordt de Windows-ACPI-thermische zone als fallback gebruikt.
Voor Intel CPU-MSR-metingen verwacht de PawnIO-route een `IntelMSR.bin` naast de executable en een compatibele PawnIO-installatie. Dit bestand zit niet in deze repository. De alternatieve WinRing0-route vereist `WinRing0x64.dll` naast de executable. Zonder die bestanden/drivers kan de app terugvallen op ACPI en kunnen sommige CPU-waarden `N/A` tonen.
NVIDIA GPU-sensordata komt via NVML (`nvml.dll`); AMD GPU-sensordata via ADL (`atiadlxx.dll`/`atiadlxy.dll`). Beschikbare waarden hangen af van GPU, driver en ondersteunde API-functies. Voor generieke GPU-belasting en VRAM wordt ook Windows PDH gebruikt.
Sommige opslagcontrollers geven geen SMART-data door aan Windows. In dat geval blijven temperatuur- of wear-velden `N/A`.
3D PC Model bekijken
Open de pagina 5. 3D PC Model. Klik op een onderdeel achter het getinte glazen zijpaneel om de bijbehorende gegevens rechts te tonen. Sleep op het model of op een component om vanuit een andere hoek te bekijken; de camera vertraagt daarna geleidelijk. De ventilatoren zijn licht geanimeerd zolang de pagina openstaat. Klik met de rechtermuisknop om de beginhoek te herstellen. CPU-belasting en package-temperatuur/-vermogen komen uit de CPU-monitor; GPU-waarden komen uit DXGI/PDH en beschikbare driver-API's; RAM komt uit Windows Memory Status en SMBIOS; opslagwaarden komen uit de eerste gevonden fysieke drive en SMART waar beschikbaar; moederbordidentiteit komt uit SMBIOS. Ventilator- en PSU-gegevens worden alleen getoond wanneer een geschikte sensor/API ze echt beschikbaar stelt. `N/A` is dus bewust geen geschatte waarde.
Let op: het 3D-model is een generieke visuele representatie en detecteert niet de exacte fysieke plaatsing of afmetingen van de componenten in de computerkast.
Telemetrie loggen
Open in het menu Tools → Start telemetry logging om de metingen naar CSV te schrijven. Kies daarna Stop telemetry logging om de wachtrij te laten wegschrijven en het bestand te sluiten. Het bestand staat standaard in `%LOCALAPPDATA%\\CoreTemp\\telemetry.csv`. De logger schrijft maximaal één rij per seconde op een afzonderlijke `std::thread`; de GUI-thread plaatst alleen een kleine snapshot in een thread-veilige wachtrij. De oudste wachtrijrij wordt verwijderd als de begrensde wachtrij ooit vol raakt.
Testen
Zie TESTPLAN.md voor de schriftelijke testgevallen, verwachte resultaten en randgevallen. Het testplan is de schriftelijke testbasis voor vereiste 53; de hieronder toegevoegde Qt- en loggerfuncties hebben afzonderlijke testgevallen. Test schoonmaak- en procesacties bij voorkeur eerst in een virtuele machine of met testbestanden en een onschuldig testproces.
Beoordelingspunten die nog externe GitHub-bewijzen vereisen
Vereiste 54: solve bug ticket (with pull request or commit message issue link and issue branch)
Status: nog uit te voeren. Maak eerst een echt bug-issue voor een reproduceerbare fout in dit project, werk op een aparte issue-branch en sluit het issue via een pull request of commitbericht met issue-link. Vul hier daarna de echte issue-, branch- en PR-/commitlinks in. Er worden geen fictieve GitHub-bewijzen gebruikt.
Vereiste 55: report a bug ticket on another project
Status: nog uit te voeren. Zoek een reproduceerbare fout in een ander open-sourceproject, controleer eerst of ze al gemeld is en dien vervolgens een duidelijke bugmelding in. Vul hier daarna de echte URL naar de externe melding in. Er wordt geen fictieve bugmelding gebruikt.
De UML en deze buildhandleiding zijn opgenomen als README-documentatie. Git-commitgeschiedenis kan niet uit een ZIP-archief worden afgeleid; behoud daarom een echte, geleidelijke commitgeschiedenis in de GitHub-repository.
Status van de overige uitbreidingen
De telemetrieklasse staat afzonderlijk in `telemetry\_logger.h/.cpp`; de Qt Core-verversingscontroller staat in `qt\_refresh\_controller.h/.cpp`. De rest van de applicatie zit nog grotendeels in `coretemp.cpp`; een volledige opsplitsing is een afzonderlijke refactor.
De GUI gebruikt nog steeds Win32/GDI voor de vensters en bediening. Qt Core wordt concreet gebruikt voor de timer en signal/slot-afhandeling; het project is dus geen volledige Qt Widgets-applicatie.
De OpenGL 3D PC Model-viewer is geïntegreerd als eigen Win32-childwindow (`PC3DView`), met WGL-context, perspectiefprojectie, glazen gaming-tower, gedetailleerde hardwaregeometrie, componentselectie, muisrotatie met inertia en zichtbaarheid-afhankelijke 60-Hz animatie. De vorm/layout van de componenten is een generiek pc-model; de waarden in het rechterpaneel komen uit de daadwerkelijk gedetecteerde hardware. Niet-ondersteunde sensoren worden expliciet als `N/A` weergegeven.
Git-commitgeschiedenis en bug tickets zijn externe GitHub-bewijzen; deze zijn bewust niet vanuit deze ZIP gefabriceerd.
Opmerkingen
`CMakeLists.txt` is de primaire buildconfiguratie; Qt 6 Core is een vereiste dependency. `coretemp.pro` blijft beschikbaar om het project ook als qmake-project in Qt Creator te openen.
`QtRefreshController` en `TelemetryLogger` zijn eigen klassen met afzonderlijke header- en sourcebestanden.
Het programma verzamelt lokaal de hardware- en systeemgegevens van de Windows-pc waarop het draait; remote monitoring is geen huidige functie.