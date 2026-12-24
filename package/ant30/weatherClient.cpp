#include "weatherClient.h"

#include <chrono>
#include <cmath>
#include <cstdlib>

namespace weather {
namespace {
constexpr double replyTimeout = 1.0;

bool validField(int field, double value){
  if(!std::isfinite(value)){
    return false;
  }
  switch(field){
    case WEATHER_AIR_TEMPERATURE:
    case WEATHER_AIR_PRESSURE:
      return value > 0.0;
    case WEATHER_WIND_DIRECTION:
      return value >= 0.0 && value <= 360.0;
    default:
      return value >= 0.0;
  }
}
}

WeatherValues values(const tDatWeath& sample){
  return {{sample.temp, sample.press, sample.water, static_cast<double>(sample.direct),
           sample.windVel, sample.windVelMax}};
}

bool validValues(const WeatherValues& sample, int mask){
  for(int i = 0; i < WEATHER_FIELD_COUNT; ++i){
    if((mask & (1 << i)) && !validField(i, sample.values[i])){
      return false;
    }
  }

  const int pressures = (1 << WEATHER_AIR_PRESSURE) | (1 << WEATHER_WATER_PRESSURE);
  const int windSpeeds = (1 << WEATHER_WIND_AVERAGE) | (1 << WEATHER_WIND_MAXIMUM);
  return ((mask & pressures) != pressures ||
          sample.values[WEATHER_WATER_PRESSURE] <= sample.values[WEATHER_AIR_PRESSURE]) &&
         ((mask & windSpeeds) != windSpeeds ||
          sample.values[WEATHER_WIND_MAXIMUM] >= sample.values[WEATHER_WIND_AVERAGE]);
}

Client::~Client(){
  close();
}

bool Client::configure(const char* host, const char* port){
  if(!host || !*host || !port){
    return false;
  }
  char* end;
  const long number = std::strtol(port, &end, 10);
  if(number <= 0 || number > 65535 || *end != '\0'){
    return false;
  }

  close();
  host_ = host;
  port_ = static_cast<int>(number);
  return true;
}

bool Client::connect(){
  if(!connection_ && !host_.empty()){
    connection_ = netclInitWithTimeOut(host_.c_str(), port_, replyTimeout);
  }
  return connection_ != nullptr;
}

void Client::close(){
  if(connection_){
    netclEnd(connection_);
    connection_ = nullptr;
  }
}

Result Client::query(int request, tDatWeath& sample){
  if(!connect()){
    return Result::NetworkError;
  }

  tReqWeath wireRequest = {request};
  netuCnvInt(reinterpret_cast<unsigned char*>(&wireRequest.reqSet));
  const int sent = netclWrite(connection_, reinterpret_cast<const unsigned char*>(&wireRequest),
                              sizeof(wireRequest));
  if(sent != static_cast<int>(sizeof(wireRequest))){
    uM1("Weather request write failed: %d", sent);
    close();
    return sent < 0 ? Result::NetworkError : Result::IncompleteExchange;
  }

  tDatWeath reply;
  auto* payload = reinterpret_cast<unsigned char*>(&reply);
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::duration<double>(replyTimeout);
  size_t received = 0;
  while(received < sizeof(reply)){
    const double remaining = std::chrono::duration<double>(deadline - Clock::now()).count();
    if(remaining <= 0.0){
      break;
    }
    netclSetTimeOut(connection_, remaining);
    const int count = netclRead(connection_, payload + received, sizeof(reply) - received);
    if(count <= 0){
      break;
    }
    received += count;
  }
  if(received != sizeof(reply)){
    uM1("Incomplete weather reply: %zu bytes", received);
    close();
    return received == 0 ? Result::NetworkError : Result::IncompleteExchange;
  }

  sample = reply;
  return sample.status == 0 && validValues(values(sample)) ? Result::Measured : Result::InvalidSample;
}

}
