# TESTPLAN — CoreTempCpp

Dit plan is bedoeld als toetsbaar testbewijs. Noteer na uitvoering de datum, Windows-versie, CPU/GPU en het resultaat. Een test die niet uitgevoerd is, mag niet als geslaagd worden afgevinkt.

## Automatische unit tests

Uitvoeren met:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

| ID | Test | Verwacht resultaat |
|---|---|---|
| UT-01 | Vergelijk twee `Sample`-objecten met dezelfde readings. | `sameReadings` geeft `true`, ook wanneer de timestamps verschillen. |
| UT-02 | Voeg dezelfde opeenvolgende reading twee keer toe aan `RingBuffer`. | De tweede reading wordt niet dubbel opgeslagen. |
| UT-03 | Voeg meer readings toe dan de buffer-capaciteit. | De buffer blijft op de ingestelde capaciteit en bewaart de nieuwste waarden. |
| UT-04 | Kopieer een gevulde `RingBuffer`, wijzig de kopie. | De oorspronkelijke buffer verandert niet; de kopie bezit eigen geheugen. |
| UT-05 | Maak een `RingBuffer` met capaciteit nul. | `std::invalid_argument` wordt gegooid. |
| UT-06 | Start `CsvLogger`, enqueue twee metingen en stop. | Logger-thread stopt correct en CSV-bestand bevat header en metingen. |
| UT-07 | Enqueue een meting met niet-beschikbare sensoren. | CSV-velden voor ontbrekende sensoren blijven leeg; er verschijnen geen fake nullen. |
| UT-08 | Start een reeds actieve logger opnieuw. | `start()` blijft idempotent; er ontstaat geen tweede worker-thread. |
| UT-09 | Stop en start de logger opnieuw op hetzelfde bestand. | De worker wordt opnieuw gestart, nieuwe regels worden toegevoegd en de CSV-header verschijnt maar één keer. |
| UT-10 | Geef een CSV-pad op waarvan de bovenliggende map niet bestaat. | `start()` geeft `false` terug en `lastError()` bevat een foutmelding. |
| UT-11 | Wijs een gevulde `RingBuffer` toe aan een andere buffer. | Copy assignment kopieert de capaciteit en waarden zonder gedeeld geheugen. |
| UT-12 | Verander alleen een sensor-availability flag tussen twee `Sample`-objecten. | `sameReadings()` behandelt deze samples niet als identiek. |

## Handmatige Windows- en hardwaretests

| ID | Test | Verwacht resultaat |
|---|---|---|
| MT-01 | Build `coretemp` met CMake op Windows 10/11 x64. | Build eindigt zonder compiler- of linkerfouten. |
| MT-02 | Start `coretemp.exe` zonder optionele sensor-DLL's. | Dashboard start; onbeschikbare sensoren worden als `--`/`N/A` getoond. |
| MT-03 | Controleer CPU-belasting en temperatuur naast Taakbeheer/een betrouwbare sensorapp. | Waarden veranderen logisch; verschillen worden gedocumenteerd. |
| MT-04 | Controleer GPU-belasting/temperatuur op NVIDIA- of AMD-systeem. | Beschikbare driverwaarden verschijnen; niet-beschikbare velden tonen `N/A`. |
| MT-05 | Start de 3D-viewer via Tools. | `coretemp3d_viewer.exe` start en status toont een live verbinding. |
| MT-06 | Selecteer CPU, GPU, RAM, moederbord, SSD, PSU en cooling in het 3D-model. | Detailpaneel toont de juiste component en alleen beschikbare data. |
| MT-07 | Sluit `coretemp.exe` terwijl de viewer open is. | Na de stale-data timeout verdwijnt de live-status en wordt geen oude data als live getoond. |
| MT-08 | Start en stop CSV-logging. | CSV-bestand verschijnt in `%LOCALAPPDATA%\CoreTempCpp\` en kan geopend worden. |
| MT-09 | Draai, zoom en reset het 3D-model. | Camera reageert correct; componentselectie blijft werken. |
| MT-10 | Laat monitor en viewer 30 minuten samen draaien. | Geen crash of onbeperkte geheugenopbouw waargenomen; noteer CPU/RAM-gebruik en eventuele UI-haperingen. |

## Uitvoeringsregistratie

| Datum | Test-ID | Omgeving | Resultaat (geslaagd/mislukt/niet uitgevoerd) | Opmerkingen |
|---|---|---|---|---|
| 2026-12-03 | UT-01 t/m UT-12 | GCC C++17 + ASan/UBSan | Geslaagd | Automatische telemetrie-/CSV-tests opnieuw uitgevoerd. |
| Nog in te vullen | MT-01 t/m MT-10 | Windows-pc van de student | Nog te verifiëren | Volledige Windows/Qt-build, beide uitvoerbare bestanden en hardwarepraktijktest blijven vereist. |


## UI-responsiviteit en 3D-viewer regressietests

| ID | Test | Verwacht resultaat |
|---|---|---|
| UI-01 | Start `coretemp.exe` en sleep het hoofdvenster over het bureaublad terwijl sensormetingen lopen. | Verplaatsen en opnieuw tekenen blijven responsief; hardwaremetingen worden niet uitgevoerd in de Win32-berichtenlus. |
| UI-02 | Stel de verversing in op 100 ms en laat het dashboard openstaan. | Metingen lopen zonder 1 ms-polling; als een meting langer duurt dan het interval, worden overlappende metingen overgeslagen in plaats van opgestapeld. |
| UI-03 | Bouw beide CMake-targets met Qt Quick 3D geïnstalleerd. | `coretemp.exe` en `coretemp3d_viewer.exe` komen in dezelfde map `build/bin` terecht. |
| UI-04 | Bouw de viewer en voer Qt-deployment uit. | Benodigde Qt-runtime-DLL's, platformplugins en Qt Quick 3D-QML-afhankelijkheden staan naast de viewer. |
| UI-05 | Open de viewer via Tools terwijl CoreTemp actief is. | De viewer start en toont een live verbinding via shared memory. Bij een fout meldt de hoofdapplicatie of de EXE ontbreekt of dat Windows de viewer niet kon starten. |


### CSV Excel-compatibiliteit
- Controleer dat de eerste regel Nederlandse kolomnamen met eenheden bevat.
- Controleer dat kolommen door puntkomma's worden gescheiden en decimalen een komma gebruiken.
- Controleer dat onbeschikbare sensormetingen lege cellen opleveren.
- Start en stop de logger meerdere keren en controleer dat er maar één headerregel staat.
- Open `telemetry_readable.csv` rechtstreeks in Nederlandstalige/Belgische Excel en controleer dat de gegevens in zes kolommen staan.
