#include "frontend.h"

int main(int argc, char** argv){
  using namespace frontend;
  if(argc == 2 && strcmp(argv[1], "--help") == 0){
    usage(argv[0], false);
    return 0;
  }
  Options settings;
  if(!options(argc, argv, false, settings)){
    usage(argv[0], false);
    return 2;
  }
  Snapshot snapshot;
  bool success = true;
  if(settings.lakeshore.host){
    Serial serial(settings.lakeshore, 2);
    for(unsigned i = 0; i < temperatureChannels; ++i){
      if(settings.channels[i]){
        double kelvin = 0.0;
        const bool valid = readTemperature(serial, i + 1, kelvin);
        updateReading(snapshot.temperature[i], valid, kelvin);
        success = success && valid;
      }
    }
  }
  if(settings.gauge.host){
    Serial serial(settings.gauge, 0);
    double pascal = 0.0;
    const bool valid = readPressure(serial, settings.gaugeChannel, pascal);
    updateReading(snapshot.pressure, valid, pascal);
    success = success && valid;
  }
  print(snapshot);
  return success ? 0 : 1;
}
