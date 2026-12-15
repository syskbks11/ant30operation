#ifndef ANT30_OBSERVATION_STATUS_PROTOCOL_H
#define ANT30_OBSERVATION_STATUS_PROTOCOL_H

#include <stdint.h>

#define TKB32_STATUS_OBSERVATION 32
#define TKB32_REQ_START_FINITE_OBSERVATION 10

enum {
  OBSERVATION_IDLE,
  OBSERVATION_RUNNING,
  OBSERVATION_COMPLETED,
  OBSERVATION_STOPPED,
  OBSERVATION_FAILED
};

typedef struct {
  uint32_t runId;
  int32_t state;
  int32_t result;
  int32_t initialized;
} ObservationStatus;

#endif
