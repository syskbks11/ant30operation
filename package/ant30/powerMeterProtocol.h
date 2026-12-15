#ifndef ANT30_POWER_METER_PROTOCOL_H
#define ANT30_POWER_METER_PROTOCOL_H

#include <stdint.h>

#define TKB32_STATUS_POWER_METER 128

enum {
  POWER_METER_DISABLED,
  POWER_METER_UNAVAILABLE,
  POWER_METER_MEASURED,
  POWER_METER_HELD
};

typedef struct {
  double dbm;
  int32_t state;
  int32_t reserved;
} PowerMeterStatus;

#endif
