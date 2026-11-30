#include "loadTemperature.h"

#include <math.h>
#include <pthread.h>

static pthread_mutex_t temperatureMutex = PTHREAD_MUTEX_INITIALIZER;
static int temperatureMode = LOAD_TEMPERATURE_AUTO;
static double manualK;
static double measuredK;

bool loadTemperatureIsValid(double kelvin){
  return isfinite(kelvin) && kelvin > 0.0;
}

bool loadTemperatureConfigure(const LoadTemperatureRequest& request){
  if(request.reserved != 0 ||
     (request.mode != LOAD_TEMPERATURE_AUTO && request.mode != LOAD_TEMPERATURE_MANUAL) ||
     (request.mode == LOAD_TEMPERATURE_MANUAL && !loadTemperatureIsValid(request.manualK))){
    return false;
  }

  pthread_mutex_lock(&temperatureMutex);
  if(request.mode == LOAD_TEMPERATURE_MANUAL){
    manualK = request.manualK;
  }
  temperatureMode = request.mode;
  pthread_mutex_unlock(&temperatureMutex);
  return true;
}

void loadTemperatureUpdateMeasured(double kelvin){
  pthread_mutex_lock(&temperatureMutex);
  measuredK = loadTemperatureIsValid(kelvin) ? kelvin : 0.0;
  pthread_mutex_unlock(&temperatureMutex);
}

LoadTemperatureStatus loadTemperatureGet(){
  pthread_mutex_lock(&temperatureMutex);
  LoadTemperatureStatus status = {manualK, measuredK, 0.0, temperatureMode,
                                  LOAD_TEMPERATURE_SOURCE_NONE};
  pthread_mutex_unlock(&temperatureMutex);

  if(status.mode == LOAD_TEMPERATURE_AUTO && status.measuredK > 0.0){
    status.effectiveK = status.measuredK;
    status.source = LOAD_TEMPERATURE_SOURCE_MEASURED;
  }
  else if(status.manualK > 0.0){
    status.effectiveK = status.manualK;
    status.source = LOAD_TEMPERATURE_SOURCE_MANUAL;
  }
  return status;
}
