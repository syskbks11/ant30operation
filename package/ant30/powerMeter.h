#ifndef ANT30_POWER_METER_H
#define ANT30_POWER_METER_H

#include "powerMeterProtocol.h"

void powerMeterInit();
void powerMeterEnd();
PowerMeterStatus powerMeterGetStatus();

#endif
