/*!
\file chop.h
\author Y.Koide
\date 2006.11.20
\brief Chopper Wheel Function
*/

#ifndef __WEATH_H__
#define __WEATH_H__

#ifdef __cplusplus
#include "weatherSettingsProtocol.h"

bool weathConfigure(const WeatherSettingsRequest& request);
/* Invalid values clear the measured sample. */
void weathUpdateMeasured(const WeatherValues& values);
struct WeatherSnapshot {
  WeatherSettingsStatus status;
  WeatherValues defaults;
  WeatherOverridesStatus overrides;
  WeatherValues effective;
};

bool weathSetDefaults(const WeatherValues& values);
struct LoadTemperatureSnapshot;
WeatherSnapshot weathGetSettings(LoadTemperatureSnapshot* load = nullptr);
WeatherValues weathGetEffective(const WeatherSnapshot& settings);

extern "C"{
#endif

  int weathInit();
  int weathEnd();
  int weathRepeat();
  int weathGetState();
  int weathGetWeath(double* weath);
  int weathGetWind(double* wind);
  int weathSetReq(int reqSet);

#ifdef __cplusplus
}
#endif
#endif //__WEATH_H__


