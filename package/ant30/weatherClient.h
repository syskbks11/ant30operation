#ifndef ANT30_WEATHER_CLIENT_H
#define ANT30_WEATHER_CLIENT_H

#include <string>

#include "weatherSettingsProtocol.h"
#include "../weather/data_penweather.h"

namespace weather {

enum class Result { Measured, NetworkError, IncompleteExchange, InvalidSample };

WeatherValues values(const tDatWeath& sample);
bool validValues(const WeatherValues& sample, int mask = WEATHER_ALL_FIELDS);

class Client {
public:
  Client() = default;
  ~Client();
  Client(const Client&) = delete;
  Client& operator=(const Client&) = delete;

  bool configure(const char* host, const char* port);
  bool connect();
  void close();
  Result query(int request, tDatWeath& sample);

private:
  std::string host_;
  int port_ = 0;
  netClass_t* connection_ = nullptr;
};

}

#endif
