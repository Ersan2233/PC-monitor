# GitHub upload — stap voor stap

1. Pak de project-ZIP uit naar een normale map, bijvoorbeeld `C:\School\CoreTempCpp`.
2. Controleer dat je in de map staat waar `CMakeLists.txt`, `coretemp.cpp`, `README.md` en `PcCase3D.qml` direct zichtbaar zijn.
3. Maak op https://github.com/new een nieuwe repository, bijvoorbeeld `CoreTempCpp`. Kies Public als je docent de repository zonder uitnodiging moet kunnen bekijken.
4. Maak op GitHub bij het aanmaken **geen** extra README, `.gitignore` of license aan; de projectmap bevat al README en `.gitignore`.
5. Open PowerShell in de projectroot en voer onderstaande commando's uit. Vervang `JOUW-NAAM` en `CoreTempCpp` door je eigen gegevens.

```powershell
git init
git add .
git status --short
```

Controleer vóór de commit dat je geen `build/`, `.qtcreator/`, `.vs/`, uitvoerbare bestanden (`.exe`) of persoonlijke logs ziet. De `.gitignore` sluit onder andere `telemetry.csv` en `telemetry_readable.csv` uit; dit zijn runtime-logs en die horen niet in je repository. Daarna:

```powershell
git commit -m "Initial commit: CoreTemp monitor and Qt Quick 3D viewer"
git branch -M main
git remote add origin https://github.com/JOUW-NAAM/CoreTempCpp.git
git push -u origin main
```

6. Open de repository op GitHub en controleer of `README.md`, `CMakeLists.txt`, de C++-bronnen, headers, QML, `tests/` en projectresourcebestanden zichtbaar zijn.
7. Kopieer de HTTPS-repositorylink naar Blackboard, zoals de opdrachtfiche vraagt.

## Eerst lokaal bouwen en starten

Gebruik voor de volledige applicatie **CMakeLists.txt**, niet alleen `coretemp.pro` (dat qmake-bestand bouwt alleen de Win32-monitor). Open de CMake-projectroot in Qt Creator met een Windows-kit die overeenkomt met de Qt 6-installatie en zorg dat Widgets, QML, Quick en Quick 3D zijn geïnstalleerd. Bouw daarna de targets `coretemp` en `coretemp3d_viewer`. CMake zet beide uitvoerbare bestanden in `build/bin`; als de juiste `windeployqt` gevonden wordt, worden de Qt-runtime en QML-plugins automatisch naast de viewer gezet.

Je kunt ook `build.bat` uitvoeren vanuit een terminal waarin de juiste CMake-, compiler- en Qt-kit beschikbaar zijn. Na een geslaagde build start je `build\bin\coretemp.exe` en gebruik je **Tools → Open 3D Gaming PC Viewer**. Als de 3D-viewer niet opent, controleer eerst dat `build\bin\coretemp3d_viewer.exe` bestaat en dat de Qt deployment naast die EXE staat.

## Nieuwe verbeteringen uploaden

Na een wijziging:

```powershell
git status
git add .
git commit -m "Describe the change clearly"
git push
```

Gebruik echte, betekenisvolle commits terwijl je werkt. Maak geen commits met terugwerkende datum om een wekelijkse geschiedenis na te bootsen.

## Let op voor grote of externe bestanden

Controleer de licentie/redistributierechten van driverbestanden en externe DLL's voordat je ze openbaar uploadt. Upload geen gebruikersinstellingen, logbestanden, API-sleutels, persoonlijke data of gegenereerde buildoutput. Als een runtimebestand niet publiek gedeeld mag worden, documenteer dan waar de gebruiker het legaal kan verkrijgen.
