#ifndef ANT30_FRONTEND_WIRE_H
#define ANT30_FRONTEND_WIRE_H

#include <netinet/in.h>
#include <array>

namespace frontend {
constexpr unsigned temperatureChannels = 8;
constexpr unsigned defaultPort = 10104;

enum State { Disabled, Unavailable, Measured, Held };

struct Reading {
  State state = Disabled;
  double value = 0.0;
};

struct Snapshot {
  std::array<Reading, temperatureChannels> temperature;
  Reading pressure;
};

bool address(const char* host, const char* port, sockaddr_in& result);
bool query(const sockaddr_in& server, Snapshot& result);
bool reply(int client, const Snapshot& snapshot);
void print(const Snapshot& snapshot);
}

#endif
