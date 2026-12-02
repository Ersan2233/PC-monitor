// MinMaxTracker.h - generic min / max tracker
#ifndef CORETEMP_MINMAXTRACKER_H
#define CORETEMP_MINMAXTRACKER_H

#include <limits>

namespace coretemp {

// Vereiste 34: 34. useful template function or class
// Klassetemplate: dezelfde code houdt het minimum en maximum bij van temperaturen (double) maar ook
// van elk ander vergelijkbaar type, zonder code te dupliceren. Gebruikt in TemperatureReading (CPU)
// en GpuStats (GPU), zodat beide exact dezelfde, geteste min/max-logica delen.
template <typename T>
class MinMaxTracker {
public:
    MinMaxTracker() : min_(std::numeric_limits<T>::max()), max_(std::numeric_limits<T>::lowest()) {}

    void add(const T& value)
    {
        if (value < min_) min_ = value;
        if (value > max_) max_ = value;
    }
    void reset()
    {
        min_ = std::numeric_limits<T>::max();
        max_ = std::numeric_limits<T>::lowest();
    }
    bool valid() const { return min_ <= max_; }      // false until the first add()
    const T& min() const { return min_; }
    const T& max() const { return max_; }

private:
    T min_;
    T max_;
};

}  // namespace coretemp

#endif  // CORETEMP_MINMAXTRACKER_H
