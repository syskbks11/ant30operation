#ifndef ANT30_FRONTEND_RPCOMFIT_H
#define ANT30_FRONTEND_RPCOMFIT_H

#include "frontendWire.h"
#include "../rpcomfit/rpcomfit.h"

#include <string>

namespace frontend {
struct Endpoint {
  const char* host = nullptr;
  unsigned device = 0;
};

struct Options {
  Endpoint lakeshore;
  Endpoint gauge;
  std::array<bool, temperatureChannels> channels = {{true, true, true}};
  unsigned gaugeChannel = 1;
  unsigned interval = 1;
  const char* bind = "127.0.0.1";
  const char* port = nullptr;
  const char* logDir = "frontend-log";
};

bool options(int argc, char** argv, bool server, Options& result);
void usage(const char* command, bool server);
unsigned number(const char* text, unsigned maximum);

class Serial {
public:
  Serial(Endpoint endpoint, WORD parity);
  ~Serial();
  Serial(const Serial&) = delete;
  Serial& operator=(const Serial&) = delete;
  bool send(const char* command);
  bool read(std::string& line);
  void disconnect();

private:
  Endpoint endpoint;
  WORD parity;
  rpcomfitctrl control = {};
};

bool numberReply(const char* text, double& value);
bool readTemperature(Serial& serial, unsigned channel, double& kelvin);
bool readPressure(Serial& serial, unsigned channel, double& pascal);
void updateReading(Reading& reading, bool valid, double value);
}

#endif
