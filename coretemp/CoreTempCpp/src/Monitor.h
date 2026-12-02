// Monitor.h - abstract base class of every hardware monitor
// Vereiste 13: 13. correct protections (for header files)
// Elke header in dit project begint met een include guard (#ifndef / #define ... #endif): een
// header die twee keer wordt ingesloten (rechtstreeks of via andere headers) wordt maar één keer
// verwerkt en geeft nooit 'redefinition of class'.
#ifndef CORETEMP_MONITOR_H
#define CORETEMP_MONITOR_H

#include <string>

namespace coretemp {

// Vereiste 7: 7. useful and correct base class
// Monitor is de gemeenschappelijke basisklasse van CpuMonitor, GpuMonitor, StorageMonitor en
// SystemMonitor. Ze bevat wat elke monitor heeft (een naam) en bepaalt wat elke monitor moet kunnen
// (init, sample, reset). Het gemeenschappelijke gedrag staat één keer hier in plaats van vier keer.
// Vereiste 8: 8. useful and correct abstract base class
// Monitor is abstract: init() en sample() zijn zuiver virtueel (= 0), omdat 'een monitor in het
// algemeen' niet weet HOE hij moet meten; enkel de afgeleide klassen weten dat. Je kan geen kale
// Monitor aanmaken, zodat je nooit per ongeluk een onvolledige monitor gebruikt.
class Monitor {
public:
    Monitor();                            // default constructor
    explicit Monitor(std::wstring name);  // parameterized constructor
    Monitor(const Monitor&) = delete;     // a monitor owns hardware handles: never copy it
    Monitor& operator=(const Monitor&) = delete;

    // Vereiste 9: 9. useful and correct virtual function
    // De destructor is virtueel: het verwijderen via een Monitor-pointer (zoals MonitorHub doet)
    // voert de destructor van de echte afgeleide klasse uit en sluit zo drivers en tellers. Ook
    // resetMinMax() en setIntervalMs() zijn virtueel, met een lege standaardversie die enkel de
    // monitors overschrijven die er iets mee doen.
    virtual ~Monitor();

    virtual void init(const std::wstring& exeDir) = 0;   // open drivers / counters
    virtual void sample() = 0;                           // take one new measurement

    // Virtual with a useful default: most monitors have no min/max or interval to reset/change,
    // so only the monitors that do (CPU, GPU, system) override these.
    virtual void resetMinMax() {}
    virtual void setIntervalMs(int ms) { (void)ms; }

    // Vereiste 39: 39. at least 4 useful const references for functions
    // Geeft een const-referentie naar de naam in plaats van een kopie, en de functie is const: ze
    // werkt ook op const monitors (MonitorHub::at() geeft const Monitor&). Hetzelfde patroon:
    // CpuMonitor::identity() en temps(), GpuMonitor::stats() en TemperatureReading::range().
    const std::wstring& name() const { return name_; }

private:
    std::wstring name_;
};

}  // namespace coretemp

#endif  // CORETEMP_MONITOR_H
