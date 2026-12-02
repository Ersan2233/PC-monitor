// tests_logic.cpp - unit tests of the pure C++ logic (no Windows API needed)
//
// Vereiste 53: 53. test-driven development (= written test plan or unit tests)
// Testgevallen T02..T05 van docs/TESTPLAN.md. Deze klassen zijn gewone C++, zodat deze tests ook op
// elke compiler draaien; tests.cpp bevat de gevallen die Windows nodig hebben.
#include "tests_common.h"

#include "Config.h"
#include "HistoryBuffer.h"
#include "MinMaxTracker.h"
#include "TemperatureReading.h"
#include "ThermalGuard.h"

#include <sstream>

namespace coretemp {
namespace tests {

int Runner::checks = 0;
int Runner::failures = 0;

/* ---- T02 template MinMaxTracker ---- */
static void testMinMax()
{
    std::cout << "T02 MinMaxTracker\n";
    MinMaxTracker<double> d;
    CHECK(!d.valid());
    d.add(50.0); d.add(40.0); d.add(70.5);
    CHECK(d.valid()); CHECK_NEAR(d.min(), 40.0); CHECK_NEAR(d.max(), 70.5);
    d.reset();
    CHECK(!d.valid());
    MinMaxTracker<int> i;     // the template works for other types too
    i.add(3); i.add(-2);
    CHECK(i.min() == -2); CHECK(i.max() == 3);
}

/* ---- T03 HistoryBuffer (new[] / delete[] / deep copy) ---- */
static void testHistoryBuffer()
{
    std::cout << "T03 HistoryBuffer\n";
    HistoryBuffer<double> h(3);
    CHECK(h.size() == 0); CHECK_NEAR(h.average(), 0.0);
    h.push(10); h.push(20); h.push(30);
    CHECK_NEAR(h.average(), 20.0);
    h.push(60);                                   // overwrites the oldest (10): 20,30,60
    CHECK(h.size() == 3); CHECK_NEAR(h.average(), 110.0 / 3.0);
    HistoryBuffer<double> copy(h);                // deep copy
    h.push(0);
    CHECK_NEAR(copy.average(), 110.0 / 3.0);      // copy is independent of the original
    HistoryBuffer<double> assigned(1);
    assigned = copy;
    CHECK(assigned.capacity() == 3); CHECK_NEAR(assigned.average(), copy.average());
    h.clear();
    CHECK(h.size() == 0);
}

/* ---- T04 TemperatureReading ---- */
static void testTemperatureReading()
{
    std::cout << "T04 TemperatureReading\n";
    TemperatureReading t(2);
    CHECK(!t.valid()); CHECK(t.cpuIndex() == 2);
    t.update(50.0); t.update(65.0); t.update(55.0);
    CHECK(t.valid()); CHECK_NEAR(t.current(), 55.0);
    CHECK_NEAR(t.range().min(), 50.0); CHECK_NEAR(t.range().max(), 65.0);
    TemperatureReading copy(t);
    t.invalidate(); t.resetRange();
    CHECK(copy.valid()); CHECK_NEAR(copy.range().max(), 65.0);   // copy unaffected
    std::ostringstream out; out << copy;
    CHECK(out.str() == "55.0");
    std::ostringstream none; none << t;
    CHECK(none.str().empty());                                    // invalid -> empty CSV cell
}

/* ---- T05 ThermalGuard ---- */
static void testThermalGuard()
{
    std::cout << "T05 ThermalGuard\n";
    ThermalGuard g(80.0, 3);
    CHECK(g.update(60) == ThermalGuard::Event::None);
    CHECK(g.update(95) == ThermalGuard::Event::None);        // one spike: average 77.5 < 80
    CHECK(g.update(95) == ThermalGuard::Event::Raised);      // average 83.3
    CHECK(g.alarmActive());
    CHECK(g.update(95) == ThermalGuard::Event::None);        // stays raised, no repeated event
    CHECK(g.update(60) == ThermalGuard::Event::None);        // window 95,95,60: average 83.3, still hot
    CHECK(g.update(60) == ThermalGuard::Event::Cleared);     // window 95,60,60: average 71.7 <= 75
    CHECK(!g.alarmActive());
    ThermalGuard def;                                        // default constructor (forwarding)
    CHECK_NEAR(def.threshold(), static_cast<double>(Config::kAlertDefault));
}

void runLogicTests()
{
    testMinMax();
    testHistoryBuffer();
    testTemperatureReading();
    testThermalGuard();
}

}  // namespace tests
}  // namespace coretemp

#ifdef CORETEMP_LOGIC_MAIN   // stand-alone build of just these tests: g++ -DCORETEMP_LOGIC_MAIN ...
int main()
{
    coretemp::tests::runLogicTests();
    std::cout << "\n" << coretemp::tests::Runner::checks << " checks, " << coretemp::tests::Runner::failures << " failed\n";
    return coretemp::tests::Runner::failures == 0 ? 0 : 1;
}
#endif
