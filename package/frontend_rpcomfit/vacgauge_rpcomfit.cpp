#include "frontend.h"

#include <cmath>

namespace frontend {
namespace {
bool receive(Serial& serial, const char* command, std::string& line){
  if(serial.send(command) && serial.read(line) && line == "\x06" &&
     serial.send("\x05") && serial.read(line)){
    return true;
  }
  serial.disconnect();
  return false;
}
}

bool readPressure(Serial& serial, unsigned channel, double& pascal){
  // Query the controller's pressure unit without changing its configuration.
  std::string line;
  if(!receive(serial, "UNI\r\n", line)){
    return false;
  }
  constexpr double pressureToPa[] = {100.0, 101325.0 / 760.0, 1.0};
  if(line.size() != 1 || line[0] < '0' || line[0] > '2'){
    return false;
  }
  const double factor = pressureToPa[line[0] - '0'];

  char command[12];
  snprintf(command, sizeof(command), "PR%u\r\n", channel);
  double pressure;
  if(!receive(serial, command, line) || line.compare(0, 2, "0,") != 0 ||
     !numberReply(line.c_str() + 2, pressure) || pressure < 0.0){
    return false;
  }
  pascal = pressure * factor;
  return std::isfinite(pascal);
}
}
