#ifndef ANT30_LO1_FREQUENCY_SETTINGS_H
#define ANT30_LO1_FREQUENCY_SETTINGS_H

#include <math.h>
#include <string.h>

#define LO1_FREQUENCY_MODE_KEY "Lo1FrequencyMode"
#define MANUAL_LO1_FREQUENCY_KEY "ManualLo1FrequencyGHz"
#define LO1_MULTIPLIER 108.0

typedef enum {
  LO1_DEVICE,
  LO1_MANUAL_DOPPLER,
  LO1_FIXED,
  LO1_INVALID
} Lo1FrequencyMode;

static inline const char* lo1FrequencyModeName(Lo1FrequencyMode mode){
  switch(mode){
    case LO1_DEVICE: return "device";
    case LO1_MANUAL_DOPPLER: return "manual-doppler";
    case LO1_FIXED: return "fixed";
    default: return "";
  }
}

static inline Lo1FrequencyMode parseLo1FrequencyMode(const char* name){
  if(!name || strcmp(name, lo1FrequencyModeName(LO1_DEVICE)) == 0){
    return LO1_DEVICE;
  }
  if(strcmp(name, lo1FrequencyModeName(LO1_MANUAL_DOPPLER)) == 0){
    return LO1_MANUAL_DOPPLER;
  }
  if(strcmp(name, lo1FrequencyModeName(LO1_FIXED)) == 0){
    return LO1_FIXED;
  }
  return LO1_INVALID;
}

static inline int validLo1Frequency(Lo1FrequencyMode mode, double ghz){
  return ghz > 0 && isfinite(ghz * (mode == LO1_FIXED ? LO1_MULTIPLIER * 1.0e9 : 1.0e9));
}

#endif
