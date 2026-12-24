#include "deviceAccess.h"
#include "weatherClient.h"
#include "../frontend_rpcomfit/frontendWire.h"
#include "../motor_rpcomfit/penguin_motor.h"
#include "../powermeter_rpcomfit/powermeterWire.h"
#include "../signalG/signalgenStatus.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/wait.h>

namespace {

bool checkWeather(){
  const char* host = confGetStr("WeathIp");
  const char* port = confGetStr("WeathPort");
  weather::Client client;
  if(!client.configure(host, port)){
    std::fputs("Weather: invalid WeathIp or WeathPort.\n", stderr);
    return false;
  }

  std::printf("Weather %s:%s\n", host, port);
  tDatWeath sample;
  switch(client.query(0, sample)){
    case weather::Result::NetworkError:
      std::fputs("Weather: could not complete the TCP exchange.\n", stderr);
      return false;
    case weather::Result::IncompleteExchange:
      std::fputs("Weather: incomplete request or reply.\n", stderr);
      return false;
    case weather::Result::InvalidSample:
      std::fprintf(stderr, "Weather: server replied, but the measurement is unusable (status=%d).\n",
                   sample.status);
      return false;
    case weather::Result::Measured:
      std::printf("Temperature %.3f K (%.3f C)  Humidity %.2f %%\n"
                  "Pressure %.3f hPa  Water vapor %.3f hPa\n"
                  "Wind direction %d deg  Mean wind %.2f m/s  Peak wind %.2f m/s\n",
                  sample.temp, sample.temp - 273.15, sample.humid, sample.press, sample.water,
                  sample.direct, sample.windVel, sample.windVelMax);
      return true;
  }
  return false;
}

bool checkFrontend(){
  const char* host = confGetStr("FeIp");
  const char* port = confGetStr("FePort");
  sockaddr_in server;
  if(!frontend::address(host, port, server)){
    std::fputs("Frontend: invalid FeIp or FePort.\n", stderr);
    return false;
  }

  std::printf("Frontend %s:%u\n", host, static_cast<unsigned>(ntohs(server.sin_port)));
  frontend::Snapshot snapshot;
  if(!frontend::query(server, snapshot)){
    std::fputs("Frontend: could not read a valid PENFRONTEND1 reply.\n", stderr);
    return false;
  }

  frontend::print(snapshot);
  bool measured = snapshot.pressure.state == frontend::Measured;
  bool missing = snapshot.pressure.state == frontend::Unavailable || snapshot.pressure.state == frontend::Held;
  for(const auto& reading : snapshot.temperature){
    measured |= reading.state == frontend::Measured;
    missing |= reading.state == frontend::Unavailable || reading.state == frontend::Held;
  }
  if(!measured || missing){
    std::fputs("Frontend: server replied, but fresh measurements are missing.\n", stderr);
    return false;
  }
  return true;
}

bool checkMotor(){
  const char* host = confGetStr("MotorIp");
  if(!host){
    host = penguinMotorDefaultIp;
  }
  in_addr address;
  if(inet_pton(AF_INET, host, &address) != 1){
    std::fputs("Motor: invalid MotorIp.\n", stderr);
    return false;
  }
  std::printf("Motor RP-COM %s (position only)\n", host);
  const struct { const char* name; unsigned id; } axes[] = {
    {"AZ", penguinMotorAzDevice}, {"EL", penguinMotorElDevice}
  };
  bool ok = true;
  for(const auto& axis : axes){
    int pulse;
    if(penguin_motor_probePulse(host, axis.id, pulse)){
      std::printf("%s (device %u): %d pulses\n", axis.name, axis.id, pulse);
    }else{
      std::fprintf(stderr, "Motor %s (device %u): no valid position reply.\n", axis.name, axis.id);
      ok = false;
    }
  }
  return ok;
}

bool checkPowerMeter(){
  const char* host = confGetStr("PowerMeterIp");
  if(!host){
    std::fputs("Power meter: set PowerMeterIp in ant30.conf.\n", stderr);
    return false;
  }
  sockaddr_in server;
  if(!powerMeterAddress(host, confGetStr("PowerMeterPort"), server)){
    std::fputs("Power meter: invalid PowerMeterIp or PowerMeterPort.\n", stderr);
    return false;
  }

  std::printf("Power meter %s:%u\n", host, static_cast<unsigned>(ntohs(server.sin_port)));
  bool use64 = false;
  double dbm;
  if(!powerMeterQuery(server, use64, dbm)){
    std::fputs("Power meter: could not read a valid reply.\n", stderr);
    return false;
  }
  if(!powerMeterValid(dbm)){
    std::fputs("Power meter: server replied, but the measurement is unavailable.\n", stderr);
    return false;
  }
  std::printf("Power %.2f dBm\n", dbm);
  return true;
}

bool checkSignalgen(){
  const char* host = confGetStr("IfIp01");
  const char* portText = confGetStr("IfPort01");
  char* end = nullptr;
  const long port = portText ? std::strtol(portText, &end, 10) : signalgenControlPort;
  sockaddr_in server = {};
  server.sin_family = AF_INET;
  if(!host || inet_pton(AF_INET, host, &server.sin_addr) != 1 ||
     (end && *end) || port < 1 || port > 65535){
    std::fputs("Signal generator: invalid IfIp01 or IfPort01.\n", stderr);
    return false;
  }
  if(server.sin_addr.s_addr != htonl(INADDR_LOOPBACK)){
    std::fputs("Signal generator: the read-only status service requires IfIp01 127.0.0.1.\n", stderr);
    return false;
  }
  server.sin_port = htons(static_cast<unsigned short>(port));
  std::printf("Signal generator %s:%ld (UDP status)\n", host, port);
  SignalgenStatus status;
  if(!querySignalgenStatus(server, status)){
    std::fputs("Signal generator: no valid read-only status reply. Check that srv_signalgen is running.\n", stderr);
    return false;
  }
  return printSignalgenStatus(status);
}

const struct { const char* name; bool (*check)(); } devices[] = {
  {"weather", checkWeather}, {"frontend", checkFrontend},
  {"motor", checkMotor}, {"powermeter", checkPowerMeter}, {"signalgen", checkSignalgen}
};

bool reserveTelemetryAccess(){
  if(!reserveDeviceAccess("ant30 or cln_telemetry is already running. No devices were contacted.")){
    return false;
  }

  // Detect running builds that predate the shared lock, including a direct tkb32 launch.
  const int result = std::system("pgrep -x -r RSDTtWPI 'ant30|tkb32' >/dev/null");
  if(result >= 0 && WIFEXITED(result)){
    const int code = WEXITSTATUS(result);
    if(code == 1){
      return true;
    }
    if(code == 0){
      std::fputs("ant30 is already running. No devices were contacted.\n", stderr);
      return false;
    }
  }
  std::fputs("Could not verify that ant30 is stopped. No devices were contacted.\n", stderr);
  return false;
}

void usage(FILE* output){
  std::fputs("Usage: cln_telemetry [all|weather|frontend|motor|powermeter|signalgen] [CONFIG]\n"
             "Defaults: all, ../etc/ant30.conf (run from tcs01/bin).\n"
             "Stop ant30 before running device checks.\n"
             "Queries the configured endpoints even when WeathUse or FeUse is disabled.\n"
             "Motor checks open each RP-COM serial channel and send only a position query.\n",
             output);
}

}

int main(int argc, char** argv){
  if(argc == 2 && std::strcmp(argv[1], "--help") == 0){
    usage(stdout);
    return 0;
  }

  const char* selection = argc >= 2 ? argv[1] : "all";
  const bool all = std::strcmp(selection, "all") == 0;
  bool (*checkOne)() = nullptr;
  for(const auto& device : devices){
    if(std::strcmp(selection, device.name) == 0){
      checkOne = device.check;
      break;
    }
  }
  if(argc > 3 || (!all && !checkOne)){
    usage(stderr);
    return 2;
  }
  if(!reserveTelemetryAccess()){
    return 1;
  }

  const char* config = argc == 3 ? argv[2] : "../etc/ant30.conf";
  if(confAddFile(config) != 0){
    std::fprintf(stderr, "Could not read config: %s\n", config);
    return 2;
  }

  std::signal(SIGPIPE, SIG_IGN);
  if(checkOne){
    return checkOne() ? 0 : 1;
  }
  bool ok = true;
  for(const auto& device : devices){
    if(!device.check()){
      ok = false;
    }
  }
  return ok ? 0 : 1;
}
