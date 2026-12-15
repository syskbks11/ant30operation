#ifndef ANT30_WEATHER_SETTINGS_PROTOCOL_H
#define ANT30_WEATHER_SETTINGS_PROTOCOL_H

#include <stdint.h>

/* May be combined with TKB32_STATUS_LOAD_TEMPERATURE. */
#define TKB32_STATUS_WEATHER 2
#define TKB32_REQ_SET_WEATHER 8
#define TKB32_STATUS_INDEPENDENT_WEATHER 16

enum {
  WEATHER_AUTO,
  WEATHER_MANUAL,
  WEATHER_INDEPENDENT
};

enum {
  WEATHER_SOURCE_NONE,
  WEATHER_SOURCE_MEASURED,
  WEATHER_SOURCE_MANUAL,
  WEATHER_SOURCE_DEFAULT,
  WEATHER_SOURCE_MIXED,
  WEATHER_SOURCE_HELD
};

enum {
  WEATHER_AIR_TEMPERATURE, /* K */
  WEATHER_AIR_PRESSURE,    /* hPa */
  WEATHER_WATER_PRESSURE,  /* hPa */
  WEATHER_WIND_DIRECTION,  /* degrees, 0 for calm and 360 for north */
  WEATHER_WIND_AVERAGE,    /* m/s */
  WEATHER_WIND_MAXIMUM,    /* m/s */
  WEATHER_FIELD_COUNT,
  WEATHER_ALL_FIELDS = (1 << WEATHER_FIELD_COUNT) - 1
};

typedef struct {
  double values[WEATHER_FIELD_COUNT];
} WeatherValues;

typedef struct {
  WeatherValues manual;
  int32_t mode;
  int32_t manualMask; /* In independent mode, one bit per manual field. */
} WeatherSettingsRequest;

typedef struct {
  WeatherValues manual;    /* Temperature 0 K means no registered values. */
  WeatherValues measured;  /* Temperature 0 K means no available values. */
  int32_t mode;
  int32_t source;
} WeatherSettingsStatus;

typedef struct {
  int32_t manualMask;
  int32_t storedManualMask;
  int32_t source[WEATHER_FIELD_COUNT];
} WeatherOverridesStatus;

#endif
