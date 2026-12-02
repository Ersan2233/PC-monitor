#include "Monitor.h"

namespace coretemp {

// Vereiste 21: 21. at least 2 default constructors
// Standaardconstructor van Monitor: geeft de monitor de naam 'Monitor', zodat een afgeleide klasse
// zonder eigen naam toch een bruikbare naam heeft.
Monitor::Monitor() : name_(L"Monitor") {}

// Vereiste 22: 22. at least 2 parameterized constructors
// Geparametriseerde constructor: afgeleide klassen geven hun naam mee (CpuMonitor 'CPU', GpuMonitor
// 'GPU', ...), zodat de naam in de basisklasse bewaard wordt.
Monitor::Monitor(std::wstring name) : name_(std::move(name)) {}

// Vereiste 24: 24. at least 2 destructors
// Destructor van Monitor: virtueel (zie Monitor.h), zodat het verwijderen via een Monitor-pointer
// de destructor van de echte afgeleide klasse uitvoert.
Monitor::~Monitor() {}

}  // namespace coretemp
