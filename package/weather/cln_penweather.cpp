#include "../ant30/weatherClient.h"

#include <arpa/inet.h>
#include <cstdio>
#include <cstring>
#include <string>

int main(int argc, char** argv){
  const char* program = std::strrchr(argv[0], '/');
  program = program ? program + 1 : argv[0];
  const bool help = argc == 2 && std::strcmp(argv[1], "--help") == 0;
  const char* host = argc == 2 ? argv[1] : "127.0.0.1";
  in_addr address;
  if(help || argc > 2 || inet_pton(AF_INET, host, &address) != 1){
    std::fprintf(help ? stdout : stderr, "Usage: %s [SERVER_IPV4] (TCP %d)\n", program, PENWEATHER_PORT);
    return help ? 0 : 2;
  }

  weather::Client client;
  const auto port = std::to_string(PENWEATHER_PORT);
  if(!client.configure(host, port.c_str())){
    std::fputs("Weather: invalid server endpoint.\n", stderr);
    return 2;
  }
  tDatWeath sample;
  switch(client.query(0, sample)){
    case weather::Result::NetworkError:
      std::fprintf(stderr, "Weather: could not get a response from %s:%s.\n", host, port.c_str());
      return 1;
    case weather::Result::IncompleteExchange:
      std::fputs("Weather: incomplete request or reply.\n", stderr);
      return 1;
    case weather::Result::InvalidSample:
      std::fprintf(stderr, "Weather: measurement unavailable (status=%d).\n", sample.status);
      return 1;
    case weather::Result::Measured:
      std::printf("Temperature %.2f C  Humidity %.2f %%\n"
                  "Pressure %.2f hPa  Water vapor %.2f hPa\n"
                  "Wind direction %d deg  Mean wind %.2f m/s  Peak wind %.2f m/s\n",
                  sample.temp - 273.15, sample.humid, sample.press, sample.water,
                  sample.direct, sample.windVel, sample.windVelMax);
      return 0;
  }
  return 1;
}
