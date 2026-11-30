#ifndef ANT30_LOAD_TEMPERATURE_H
#define ANT30_LOAD_TEMPERATURE_H

#include "loadTemperatureProtocol.h"

bool loadTemperatureConfigure(const LoadTemperatureRequest& request);
/* A non-finite or non-positive measurement clears the measured value. */
void loadTemperatureUpdateMeasured(double kelvin);
LoadTemperatureStatus loadTemperatureGet();
bool loadTemperatureIsValid(double kelvin);

#endif
