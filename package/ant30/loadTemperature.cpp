#include "loadTemperature.h"

#include <math.h>
#include <pthread.h>

static pthread_mutex_t temperatureMutex = PTHREAD_MUTEX_INITIALIZER;
static int manualMask;
static LoadTemperatureValues manual;
static LoadTemperatureValues measured;
static LoadTemperatureValues defaults;
static LoadWeatherTracking weatherTracking;
static double weatherAirKelvin;
static double trackedLoadKelvin;
static bool trackingLive;
static const int loadBit = 1 << LOAD_TEMPERATURE_LOAD;

bool loadTemperatureIsValid(double kelvin){
  return isfinite(kelvin) && kelvin > 0.0;
}

static bool validMode(int mode){
  return mode == LOAD_TEMPERATURE_AUTO || mode == LOAD_TEMPERATURE_MANUAL;
}

// Called with temperatureMutex held when the weather or tracking settings change.
static void updateWeatherTracking(){
  const double next = weatherAirKelvin + weatherTracking.offsetC;
  trackingLive = weatherTracking.enabled && loadTemperatureIsValid(weatherAirKelvin) &&
                 loadTemperatureIsValid(next);
  if(trackingLive){
    trackedLoadKelvin = next;
  }
  else if(!weatherTracking.enabled){
    trackedLoadKelvin = 0.0;
  }
}

bool loadTemperatureConfigure(const LoadTemperatureRequest& request){
  if(request.reserved != 0 || !validMode(request.mode) ||
     (request.mode == LOAD_TEMPERATURE_MANUAL && !loadTemperatureIsValid(request.manualK))){
    return false;
  }

  pthread_mutex_lock(&temperatureMutex);
  weatherTracking.enabled = 0;
  updateWeatherTracking();
  if(request.mode == LOAD_TEMPERATURE_MANUAL){
    manual.kelvin[LOAD_TEMPERATURE_LOAD] = request.manualK;
    manualMask |= loadBit;
  }
  else{
    manualMask &= ~loadBit;
  }
  pthread_mutex_unlock(&temperatureMutex);
  return true;
}

bool loadTemperatureConfigure(const LoadTemperaturesRequest& request){
  const LoadWeatherTrackingRequest settings = {request, {}};
  return loadTemperatureConfigure(settings);
}

bool loadTemperatureConfigure(const LoadWeatherTrackingRequest& settings){
  const LoadTemperaturesRequest& request = settings.temperatures;
  const LoadWeatherTracking& tracking = settings.tracking;
  if(tracking.reserved != 0 || (tracking.enabled != 0 && tracking.enabled != 1) ||
     !isfinite(tracking.offsetC)){
    return false;
  }
  int mask;
  if(request.mode == LOAD_TEMPERATURE_INDEPENDENT){
    if((request.manualMask & ~LOAD_TEMPERATURE_ALL) != 0){
      return false;
    }
    mask = request.manualMask;
  }
  else{
    if(request.manualMask != 0 || !validMode(request.mode)){
      return false;
    }
    mask = request.mode == LOAD_TEMPERATURE_MANUAL ? LOAD_TEMPERATURE_ALL : 0;
  }

  if(tracking.enabled && (mask & loadBit)){
    return false;
  }
  for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
    if((mask & (1 << i)) && !loadTemperatureIsValid(request.manual.kelvin[i])){
      return false;
    }
  }

  pthread_mutex_lock(&temperatureMutex);
  for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
    if(mask & (1 << i)){
      manual.kelvin[i] = request.manual.kelvin[i];
    }
  }
  manualMask = mask;
  weatherTracking = tracking;
  updateWeatherTracking();
  pthread_mutex_unlock(&temperatureMutex);
  return true;
}

void loadTemperatureSetDefaults(const LoadTemperatureValues& values){
  pthread_mutex_lock(&temperatureMutex);
  for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
    defaults.kelvin[i] = loadTemperatureIsValid(values.kelvin[i]) ? values.kelvin[i] : 0.0;
  }
  pthread_mutex_unlock(&temperatureMutex);
}

void loadTemperatureUpdateMeasured(double kelvin){
  pthread_mutex_lock(&temperatureMutex);
  measured.kelvin[LOAD_TEMPERATURE_LOAD] = loadTemperatureIsValid(kelvin) ? kelvin : 0.0;
  pthread_mutex_unlock(&temperatureMutex);
}

void loadTemperatureUpdateMeasured(const LoadTemperatureValues& values){
  pthread_mutex_lock(&temperatureMutex);
  for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
    measured.kelvin[i] = loadTemperatureIsValid(values.kelvin[i]) ? values.kelvin[i] : 0.0;
  }
  pthread_mutex_unlock(&temperatureMutex);
}

void loadTemperatureUpdateWeather(double airKelvin){
  pthread_mutex_lock(&temperatureMutex);
  weatherAirKelvin = airKelvin;
  updateWeatherTracking();
  pthread_mutex_unlock(&temperatureMutex);
}

LoadTemperatureSnapshot loadTemperatureGetSettings(){
  pthread_mutex_lock(&temperatureMutex);
  const int legacyMode = manualMask ? LOAD_TEMPERATURE_MANUAL : LOAD_TEMPERATURE_AUTO;
  LoadTemperatureSnapshot snapshot = {
    {manual, measured, defaults, {}, legacyMode, {}, manualMask}, weatherTracking
  };
  const double trackedKelvin = trackedLoadKelvin;
  const int trackedSource = trackingLive ? LOAD_TEMPERATURE_SOURCE_WEATHER :
                                           LOAD_TEMPERATURE_SOURCE_WEATHER_HELD;
  pthread_mutex_unlock(&temperatureMutex);

  LoadTemperaturesStatus& status = snapshot.temperatures;
  for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
    if(status.manualMask & (1 << i)){
      status.effective.kelvin[i] = status.manual.kelvin[i];
      status.source[i] = LOAD_TEMPERATURE_SOURCE_MANUAL;
    }
    else if(status.measured.kelvin[i] > 0.0){
      status.effective.kelvin[i] = status.measured.kelvin[i];
      status.source[i] = LOAD_TEMPERATURE_SOURCE_MEASURED;
    }
    else if(status.defaults.kelvin[i] > 0.0){
      status.effective.kelvin[i] = status.defaults.kelvin[i];
      status.source[i] = LOAD_TEMPERATURE_SOURCE_DEFAULT;
    }
  }
  if(trackedKelvin > 0.0){
    status.effective.kelvin[LOAD_TEMPERATURE_LOAD] = trackedKelvin;
    status.source[LOAD_TEMPERATURE_LOAD] = trackedSource;
  }
  return snapshot;
}
