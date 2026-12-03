# 3D-viewer starten en UI-vloeiendheid

## Waarom de oude foutmelding verscheen

De Win32-hoofdapplicatie start een tweede programma: `coretemp3d_viewer.exe`. De oude launchcode controleerde niet of de viewer-EXE in dezelfde map stond en gaf één algemene foutmelding voor zowel een ontbrekend bestand als een ontbrekende Qt-DLL.

De nieuwe CMake-configuratie zet beide EXE-bestanden in `build/bin`. Als Qt 6 Quick 3D tijdens configuratie niet gevonden wordt, bouwt CMake bewust alleen de hoofdmonitor en meldt het dat de 3D-viewer niet wordt aangemaakt.

## Correct bouwen

1. Installeer een Qt 6 Windows-kit met Widgets, QML, Quick en Quick 3D. Gebruik een compiler die overeenkomt met de Qt-kit (MSVC bij MSVC-Qt of MinGW bij MinGW-Qt).
2. Open de projectroot via `CMakeLists.txt` in Qt Creator en selecteer diezelfde kit.
3. Build alle targets, of voer `build.bat` uit vanuit de bijbehorende Qt-kit terminal.
4. Controleer dat beide bestanden bestaan:
   - `build/bin/coretemp.exe`
   - `build/bin/coretemp3d_viewer.exe`
5. CMake voert `windeployqt` na de viewer-build automatisch uit als het programma uit de gebruikte Qt-kit wordt gevonden.
6. Start `coretemp.exe` vanuit `build/bin` en kies **Tools → Open 3D Gaming PC Viewer**.

Gebruik voor de volledige applicatie `CMakeLists.txt`; het oude `coretemp.pro`-bestand is alleen een qmake-configuratie voor de Win32-hoofdmonitor.

## Als de viewer nog steeds niet start

- **Viewer executable is missing:** het CMake-target `coretemp3d_viewer` is niet gebouwd. Controleer of Qt Quick 3D gevonden is en build alle targets.
- **Windows found the viewer, but could not start it:** controleer de vermelde Windows-foutcode. Een ontbrekende DLL/Qt-plugin wijst meestal op deployment. Open de Qt-kit terminal en voer vanuit de projectroot uit:

  ```powershell
  windeployqt --compiler-runtime --no-translations --qmldir . .\build\bin\coretemp3d_viewer.exe
  ```

- **QML error in the viewer:** lees de QML-bestandsnaam en regelnummers in het foutvenster; de executable is dan al gestart, maar een QML-import of scènecomponent kon niet laden.

## Vloeiender verversen en vensters verplaatsen

- Hardware- en drivermetingen lopen nu op een worker thread met lagere prioriteit dan de normale GUI-thread.
- De worker post een bericht zodra een sample klaar is. De GUI-thread werkt daarna de Win32-velden bij; de worker wacht op die hand-off voordat hij opnieuw meet. Hierdoor lezen UI en worker niet tegelijk in dezelfde monitorobjecten.
- Als een sample langer duurt dan het ingestelde refresh-interval, wordt een timerpuls overgeslagen in plaats van dat meerdere samples zich opstapelen.
- De kleinste sensorverversing is nu 100 ms; de standaard is 500 ms. Polling elke 1 ms kan sensordrivers overmatig belasten en is geen zinvolle hardwaremeetfrequentie.

De geautomatiseerde telemetrie-/CSV-tests zijn uitgevoerd en geslaagd. De volledige Windows/Qt-build, viewer-start en daadwerkelijke sleep/FPS-test moeten nog op de Windows-pc met de gekozen Qt-kit worden uitgevoerd.
