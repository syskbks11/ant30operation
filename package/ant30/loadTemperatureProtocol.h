#ifndef ANT30_LOAD_TEMPERATURE_PROTOCOL_H
#define ANT30_LOAD_TEMPERATURE_PROTOCOL_H

#include <stdint.h>

/* Request the optional extension of the existing status reply. */
#define TKB32_STATUS_LOAD_TEMPERATURE 1
#define TKB32_REQ_SET_LOAD_TEMPERATURE 7
#define TKB32_STATUS_ENVIRONMENT_DEFAULTS 4
#define TKB32_REQ_SET_LOAD_TEMPERATURES 9
#define TKB32_STATUS_INDEPENDENT_TEMPERATURES 8
#define TKB32_STATUS_LOAD_WEATHER_TRACKING 64
#define TKB32_REQ_SET_LOAD_WEATHER_TRACKING 11

enum {
  LOAD_TEMPERATURE_AUTO,
  LOAD_TEMPERATURE_MANUAL,
  LOAD_TEMPERATURE_INDEPENDENT
};

enum {
  LOAD_TEMPERATURE_SOURCE_NONE,
  LOAD_TEMPERATURE_SOURCE_MEASURED,
  LOAD_TEMPERATURE_SOURCE_MANUAL,
  LOAD_TEMPERATURE_SOURCE_DEFAULT,
  LOAD_TEMPERATURE_SOURCE_WEATHER,
  LOAD_TEMPERATURE_SOURCE_WEATHER_HELD
};

typedef struct {
  double manualK;
  int32_t mode;
  int32_t reserved;
} LoadTemperatureRequest;

typedef struct {
  double manualK;    /* Zero indicates no registered value. */
  double measuredK;  /* Zero indicates no available measurement. */
  double effectiveK;
  int32_t mode;
  int32_t source;
} LoadTemperatureStatus;

enum {
  LOAD_TEMPERATURE_LOAD,
  LOAD_TEMPERATURE_BOX,
  LOAD_TEMPERATURE_COUNT,
  LOAD_TEMPERATURE_ALL = (1 << LOAD_TEMPERATURE_COUNT) - 1
};

typedef struct {
  double kelvin[LOAD_TEMPERATURE_COUNT]; /* 0 K means unavailable. */
} LoadTemperatureValues;

typedef struct {
  LoadTemperatureValues manual;
  int32_t mode;
  int32_t manualMask; /* In independent mode, one bit per temperature. */
} LoadTemperaturesRequest;

typedef struct {
  LoadTemperatureValues manual;
  LoadTemperatureValues measured;
  LoadTemperatureValues defaults;
  LoadTemperatureValues effective;
  int32_t mode;
  int32_t source[LOAD_TEMPERATURE_COUNT];
  int32_t manualMask;
} LoadTemperaturesStatus;

typedef struct {
  double offsetC;
  int32_t enabled;
  int32_t reserved;
} LoadWeatherTracking;

typedef struct {
  LoadTemperaturesRequest temperatures;
  LoadWeatherTracking tracking;
} LoadWeatherTrackingRequest;

#endif
