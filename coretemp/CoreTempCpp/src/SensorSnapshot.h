// SensorSnapshot.h - the most important readings of one measurement round
#ifndef CORETEMP_SENSORSNAPSHOT_H
#define CORETEMP_SENSORSNAPSHOT_H

#include "TemperatureReading.h"

namespace coretemp {

struct SensorSnapshot {
    TemperatureReading cpuTemp;     // copies of the live readings (uses the copy constructor)
    TemperatureReading gpuTemp;
    double cpuLoadPercent  = 0.0;
    double cpuPowerWatt    = 0.0;
    double gpuLoadPercent  = 0.0;
    double ramPercent      = 0.0;

    /* hottest valid temperature of CPU and GPU; returns false when neither sensor works */
    bool hottest(double& celsius) const
    {
        bool any = false;
        celsius = 0.0;
        if (cpuTemp.valid()) { celsius = cpuTemp.current(); any = true; }
        if (gpuTemp.valid() && (!any || gpuTemp.current() > celsius)) { celsius = gpuTemp.current(); any = true; }
        return any;
    }
};

}  // namespace coretemp

#endif  // CORETEMP_SENSORSNAPSHOT_H
