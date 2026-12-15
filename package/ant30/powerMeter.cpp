#include "powerMeter.h"

#include "../powermeter_rpcomfit/powermeterWire.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>

#include "../libtkb/src/conf/conf.h"

namespace {
std::mutex mutex;
std::condition_variable wakeup;
std::thread worker;
bool stopping;
PowerMeterStatus status;

void monitor(sockaddr_in address){
  bool use64 = false;
  std::unique_lock<std::mutex> lock(mutex);
  while(!stopping){
    lock.unlock();
    double dbm = 0.0;
    const bool received = powerMeterQuery(address, use64, dbm);
    lock.lock();
    if(received && powerMeterValid(dbm)){
      status.dbm = dbm;
      status.state = POWER_METER_MEASURED;
    }
    else if(status.state == POWER_METER_MEASURED){
      status.state = POWER_METER_HELD;
    }
    wakeup.wait_for(lock, std::chrono::seconds(1), []{ return stopping; });
  }
}
}

void powerMeterInit(){
  const char* host = confGetStr("PowerMeterIp");
  if(!host || !*host){
    return;
  }
  sockaddr_in address;
  std::lock_guard<std::mutex> lock(mutex);
  status.state = POWER_METER_UNAVAILABLE;
  if(!powerMeterAddress(host, confGetStr("PowerMeterPort"), address)){
    fprintf(stderr, "Invalid PowerMeterIp or PowerMeterPort.\n");
    return;
  }
  stopping = false;
  try{
    worker = std::thread(monitor, address);
  }catch(const std::system_error& error){
    fprintf(stderr, "Could not start the power meter monitor: %s\n", error.what());
  }
}

void powerMeterEnd(){
  {
    std::lock_guard<std::mutex> lock(mutex);
    stopping = true;
  }
  wakeup.notify_one();
  if(worker.joinable()){
    worker.join();
  }
}

PowerMeterStatus powerMeterGetStatus(){
  std::lock_guard<std::mutex> lock(mutex);
  return status;
}
