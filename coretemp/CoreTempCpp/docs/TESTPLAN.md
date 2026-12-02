# Testplan Core Temp

Vereiste 53: test-driven development. De geautomatiseerde gevallen staan in `tests/tests_logic.cpp` (pure C++, draait overal) en
`tests/tests.cpp` (heeft Windows nodig). De handmatige gevallen (M01…) test je in de gebouwde applicatie.
Een test is geslaagd als het werkelijke resultaat gelijk is aan het verwachte resultaat.

## Geautomatiseerde unit tests

| Nr | Onderdeel | Actie | Verwacht resultaat |
|---|---|---|---|
| T01 | `str::` hulpfuncties | `format` met `std::wstring`-argument, `formatBytes(1536)`, `formatRate(2 MB)`, `containsNoCase`, `widen/narrow` | `"Ryzen-7"`, `"2 KB"`, `"2.0 MB/s"`, hoofdletterongevoelig zoeken, ronde heen en weer |
| T02 | `MinMaxTracker<T>` | waarden 50, 40, 70.5 toevoegen; `reset`; ook met `int` | min 40, max 70.5; na reset niet geldig; werkt voor `int` |
| T03 | `HistoryBuffer<T>` | 3 plaatsen, 4 waarden pushen; kopiëren en origineel wijzigen; toewijzen | gemiddelde van de laatste 3; kopie blijft onaangetast (diepe kopie); toewijzing kopieert capaciteit en inhoud |
| T04 | `TemperatureReading` | `update` ×3, kopiëren, `invalidate`, `resetRange`, naar stream schrijven | min/max correct, kopie onaangetast, `"55.0"`, ongeldige meting schrijft niets |
| T05 | `ThermalGuard` | drempel 80 °C, venster 3: 60, 95, 95, 95, 60, 60 | één piek geeft geen alarm; alarm bij gemiddelde ≥ 80; één melding; wissen bij gemiddelde ≤ 75 (hysterese) |
| T06 | `Settings` | waarden wijzigen en opslaan; nieuw object laadt ze terug; ongeldige waarden | waarden blijven na "herstart" behouden; thema 99 wordt 0, 100000 ms wordt 2000, 5 °C wordt 40 |
| T07 | `CsvLogger` | `start`, `onSnapshot`, `stop`; ongeldig pad | hoofdregel + rij `…,61.5,42,…`; niets geschreven vóór `start`; ongeldig pad geeft `std::runtime_error` |
| T08 | `Monitor` / `MonitorHub` (polymorfisme) | 3 nep-monitors van 2 verschillende types in één hub; 2× `sampleAll`, `resetAll` | elk type voert zijn eigen `sample()` uit (4 samples, teller 20); standaard `resetMinMax` doet niets; `Monitor`, `TemperatureSource` en `GpuBackend` zijn abstract |
| T09 | Temperatuurbronnen met nep-register | `AmdTctlSource`, `IntelDtsSource` met `FakeRegisters` | AMD 60 °C (Tjmax 95), Intel 2 kernen 60 °C (Tjmax 100); gebruik via basisklasse |
| T10 | Excepties | `PawnIoModule::open` op een map zonder PawnIO; `readBinaryFile` op ontbrekend bestand | `HardwareException` met leesbare tekst; `std::runtime_error` |
| T11 | `ControlMeta`, thema's | `pack` → `unpack`; aantal thema's | alle velden gelijk; 11 thema's; `Kind` is 1 byte |
| T12 | `SystemCleaner` | map met 2 bestanden (1000 + 500 bytes) scannen en wissen; thread starten | 1500 bytes, 2 bestanden; scannen wist niets, wissen wel (ook submap); de thread meldt zich af en `takeFinished` meldt dat precies één keer |
| T13 | `ProcessManager`, `ProcessInfo` | top 5 processen; kopie van `ProcessInfo` | ten hoogste 5, aflopend op geheugen; kopie gelijk aan origineel |

## Handmatige testen (GUI en echte hardware)

| Nr | Actie | Verwacht resultaat |
|---|---|---|
| M01 | Programma starten als administrator | Venster met 4 tabs; CPU-, GPU-, geheugen- en schijfwaarden verschijnen en verversen |
| M02 | Menu *Options → Theme*: elk van de 11 thema's kiezen | Hele venster (achtergrond, knoppen, orbs, menubalk, titelbalk) krijgt meteen de kleur, zonder dat je op knoppen moet drukken |
| M03 | Thema kiezen, programma sluiten en opnieuw starten | Hetzelfde thema is actief (`coretemp.ini`) |
| M04 | *Tools → Refresh Frequency* op 250 ms zetten, herstarten | Waarden verversen sneller; keuze blijft behouden |
| M05 | *Always on top* aanvinken, herstarten | Venster blijft bovenaan; vinkje blijft |
| M06 | Tab *System Cleaner*: *Scan Junk Files* | Status "Scanning…", venster blijft reageren; daarna "Scan complete" met groottes per map |
| M07 | *Clean Junk Files*, bevestigen | Status "Cleaning Junk…", daarna "Cleanup complete"; vrijgemaakte ruimte stijgt; tweede klik tijdens bezig toont "Busy, please wait…" |
| M08 | Tab *System Optimizer*: RAM flushen, DNS flushen, energieprofiel wisselen | Statusregels "Trimmed n Procs", "Flushed OK", "High Performance"/"Balanced"; profiel blijft na herstart |
| M09 | Tab *Process Manager*: *Refresh*, *Boost*, *End Top* (bevestigen) | Top-10 op geheugen; boost zet prioriteit hoog; proces wordt beëindigd na bevestiging |
| M10 | *Tools → CSV logging* aanvinken, 10 s wachten, uitvinken | `coretemp_log.csv` bevat hoofdregel + ±10 rijen; vinkje volgt de toestand |
| M11 | `AlertCelsius=40` in `coretemp.ini` zetten, herstarten | Titelbalk toont "Core Temp - HIGH TEMPERATURE nn°C" en de taakbalkknop knippert; titel keert terug als het onder de drempel daalt |
| M12 | PawnIO niet installeren (of `AMDFamily17.bin` verwijderen) en starten | Statusregel toont "Sensor: ACPI Thermal Zone (reden)" in plaats van een crash |
| M13 | *Tools → Reset Min/Max Readings* | Min/Max van CPU- en GPU-temperatuur beginnen opnieuw; netwerktotalen op 0 |
