#ifndef POWERMETER_WIRE_H
#define POWERMETER_WIRE_H

#include <netinet/in.h>

constexpr int powerMeterDefaultPort = 10003;
constexpr double powerMeterInvalid = -999.0;

bool powerMeterAddress(const char* host, const char* port, sockaddr_in& address);
bool powerMeterValid(double dbm);
bool powerMeterQuery(const sockaddr_in& address, bool& use64, double& dbm);
// Handles one request on a nonblocking connection.
bool powerMeterReply(int socket, double dbm);

#endif
