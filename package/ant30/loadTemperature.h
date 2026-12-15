#ifndef ANT30_LOAD_TEMPERATURE_H
#define ANT30_LOAD_TEMPERATURE_H

#include "loadTemperatureProtocol.h"

bool loadTemperatureConfigure(const LoadTemperatureRequest& request);
bool loadTemperatureConfigure(const LoadTemperaturesRequest& request);
bool loadTemperatureConfigure(const LoadWeatherTrackingRequest& request);
void loadTemperatureSetDefaults(const LoadTemperatureValues& values);
/* A non-finite or non-positive measurement clears the measured value. */
void loadTemperatureUpdateMeasured(double kelvin);
void loadTemperatureUpdateMeasured(const LoadTemperatureValues& values);
/* Zero indicates that neither measured nor manually set air temperature is available. */
void loadTemperatureUpdateWeather(double airKelvin);
struct LoadTemperatureSnapshot {
  LoadTemperaturesStatus temperatures;
  LoadWeatherTracking tracking;
};

LoadTemperatureSnapshot loadTemperatureGetSettings();
bool loadTemperatureIsValid(double kelvin);

#endif
