#ifndef PENGUIN_POWER_H
#define PENGUIN_POWER_H

/**
 * Communication with powermeter
 * Script for 30-cm telescope at Antarctica
 * 2025.1.24 written by ENOHI Rina for RPCOMFIT protcol for communication
 */

#include "../rpcomfit/rpcomfit.h"

typedef struct penguin_power_s {
  rpcomfitctrl* pctrl;   // デバイス制御のポインタ
} penguin_power_t;


penguin_power_t* penguin_power_init(char* ipaddress, const unsigned int deviceid);
void penguin_power_fitopen(penguin_power_t* ppenpwr);
void penguin_power_fitclose(penguin_power_t* ppenpwr);
int penguin_power_end(penguin_power_t* ppenpwr);

#define penguin_power_getDeviceid(x)         ((x)->pctrl->deviceid)

//int penguin_power_sendData(penguin_power_t* ppenpwr, const char* const cmd);
//int penguin_power_sendrecvData(penguin_power_t* ppenpwr, const char* const cmd, char* buffer);

void get_current_time(char *buffer, int size);
bool penguin_power_read(penguin_power_t* meter, double& dbm, const char** error = nullptr);
float get_power(penguin_power_t* ppenpwr);
unsigned int penguin_power_device_id(const char* value);

#endif
