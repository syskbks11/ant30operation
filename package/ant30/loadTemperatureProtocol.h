#ifndef ANT30_LOAD_TEMPERATURE_PROTOCOL_H
#define ANT30_LOAD_TEMPERATURE_PROTOCOL_H

#include <stdint.h>

/* Request the optional extension of the existing status reply. */
#define TKB32_STATUS_LOAD_TEMPERATURE 1
#define TKB32_REQ_SET_LOAD_TEMPERATURE 7

enum {
  LOAD_TEMPERATURE_AUTO,
  LOAD_TEMPERATURE_MANUAL
};

enum {
  LOAD_TEMPERATURE_SOURCE_NONE,
  LOAD_TEMPERATURE_SOURCE_MEASURED,
  LOAD_TEMPERATURE_SOURCE_MANUAL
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

#endif
