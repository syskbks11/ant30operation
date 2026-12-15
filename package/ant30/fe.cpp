#include "fe.h"

#include <ctime>

#include "configuration.h"
#include "controlBoard.h"
#include "errno.h"
#include "../frontend_rpcomfit/frontendWire.h"

#include <chrono>
#include <condition_variable>
#include <limits>
#include <mutex>
#include <thread>

namespace {
using namespace frontend;

std::mutex mutex;
std::condition_variable wakeup;
std::thread worker;
Snapshot snapshot;
bool enabled;
bool connected;
bool stopping;

void hold(Reading& reading){
  if(reading.state == Measured){
    reading.state = Held;
  }
}

void keepAvailable(Reading& current, const Reading& incoming){
  if(incoming.state == Unavailable && current.state >= Measured){
    hold(current);
  }else{
    current = incoming;
  }
}

void monitor(sockaddr_in server){
  std::unique_lock<std::mutex> lock(mutex);
  while(!stopping){
    lock.unlock();
    Snapshot received;
    const bool success = query(server, received);
    lock.lock();
    connected = success;
    for(unsigned i = 0; i < temperatureChannels; ++i){
      if(success){
        keepAvailable(snapshot.temperature[i], received.temperature[i]);
      }else{
        hold(snapshot.temperature[i]);
      }
    }
    if(success){
      keepAvailable(snapshot.pressure, received.pressure);
    }else{
      hold(snapshot.pressure);
    }
    wakeup.wait_for(lock, std::chrono::seconds(1), []{ return stopping; });
  }
}

int status(){
  if(!enabled){
    return 0;
  }
  if(!connected){
    return FE_NET_ERR;
  }
  for(const auto& reading : snapshot.temperature){
    if(reading.state == Unavailable || reading.state == Held){
      return FE_NET_DAT_ERR;
    }
  }
  return snapshot.pressure.state == Unavailable || snapshot.pressure.state == Held ? FE_NET_DAT_ERR : 0;
}

double displayValue(const Reading& reading){
  return reading.state >= Measured ? reading.value : std::numeric_limits<double>::quiet_NaN();
}
}

int feInit(){
  feEnd();
  if(controlBoardGetFrontEnd() != CONTROL_BOARD_USE_FULL){
    return FE_NOT_USE;
  }
  sockaddr_in server;
  const char* host = confGetStr("FeIp");
  const char* port = confGetStr("FePort");
  if(!frontend::address(host, port, server)){
    uM("feInit(); invalid FeIp or FePort");
    return FE_PARAM_ERR;
  }
  std::lock_guard<std::mutex> lock(mutex);
  enabled = true;
  stopping = false;
  try{
    worker = std::thread(monitor, server);
  }catch(const std::system_error& error){
    enabled = false;
    uM1("feInit(); could not start frontend monitor: %s", error.what());
    return FE_NET_ERR;
  }
  return 0;
}

int feEnd(){
  {
    std::lock_guard<std::mutex> lock(mutex);
    stopping = true;
  }
  wakeup.notify_one();
  if(worker.joinable()){
    worker.join();
  }
  std::lock_guard<std::mutex> lock(mutex);
  enabled = false;
  connected = false;
  snapshot = {};
  return 0;
}

int feRepeat(){
  std::lock_guard<std::mutex> lock(mutex);
  return status();
}

int feGetStatus(double* temperature, double* pressure){
  std::lock_guard<std::mutex> lock(mutex);
  *temperature = std::numeric_limits<double>::quiet_NaN();
  for(const auto& reading : snapshot.temperature){
    if(reading.state != Disabled){
      *temperature = displayValue(reading);
      break;
    }
  }
  *pressure = displayValue(snapshot.pressure);
  return status();
}
