#include "frontend.h"

namespace frontend {
bool readTemperature(Serial& serial, unsigned channel, double& kelvin){
  char command[24];
  snprintf(command, sizeof(command), "KRDG? %u\r\n", channel);
  std::string line;
  if(!serial.send(command) || !serial.read(line)){
    serial.disconnect();
    return false;
  }
  return numberReply(line.c_str(), kelvin) && kelvin > 0.0;
}
}
