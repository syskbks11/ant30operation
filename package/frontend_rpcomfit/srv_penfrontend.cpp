#include "frontend.h"

#include <poll.h>
#include <sys/stat.h>

#include <chrono>
#include <condition_variable>
#include <csignal>
#include <ctime>
#include <mutex>
#include <thread>

namespace {
using namespace frontend;
volatile std::sig_atomic_t interrupted = 0;

void stop(int){
  interrupted = 1;
}

struct Service {
  std::mutex mutex;
  std::condition_variable wakeup;
  bool stopping = false;
  Snapshot snapshot;
};

void logReading(const char* directory, const char* filename, unsigned channel, double value){
  if(!directory){
    return;
  }
  const std::string path = std::string(directory) + '/' + filename;
  FILE* file = fopen(path.c_str(), "a");
  if(!file){
    perror(path.c_str());
    return;
  }
  const time_t now = time(nullptr);
  tm utc = {};
  char timestamp[32];
  gmtime_r(&now, &utc);
  strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc);
  fprintf(file, "%s,%u,%.12g\n", timestamp, channel, value);
  if(fclose(file) != 0){
    perror(path.c_str());
  }
}

void sample(Service& service, const Options& settings, bool lake){
  Serial serial(lake ? settings.lakeshore : settings.gauge, lake ? 2 : 0);
  std::unique_lock<std::mutex> lock(service.mutex);
  while(!service.stopping){
    const auto next = std::chrono::steady_clock::now() + std::chrono::seconds(settings.interval);
    const unsigned first = lake ? 1 : settings.gaugeChannel;
    const unsigned last = lake ? temperatureChannels : settings.gaugeChannel;
    for(unsigned channel = first; channel <= last && !service.stopping; ++channel){
      if(lake && !settings.channels[channel - 1]){
        continue;
      }
      lock.unlock();
      double value = 0.0;
      const bool valid = lake ? readTemperature(serial, channel, value) : readPressure(serial, channel, value);
      if(valid){
        logReading(settings.logDir, lake ? "lakeshore.csv" : "vacgauge.csv", channel, value);
      }
      lock.lock();
      Reading& reading = lake ? service.snapshot.temperature[channel - 1] : service.snapshot.pressure;
      updateReading(reading, valid, value);
    }
    service.wakeup.wait_until(lock, next, [&]{ return service.stopping; });
  }
}
}

int main(int argc, char** argv){
  if(argc == 2 && strcmp(argv[1], "--help") == 0){
    usage(argv[0], true);
    return 0;
  }
  Options settings;
  sockaddr_in bindAddress;
  if(!options(argc, argv, true, settings) || !address(settings.bind, settings.port, bindAddress)){
    usage(argv[0], true);
    return 2;
  }
  if(settings.logDir){
    struct stat info;
    if((mkdir(settings.logDir, 0755) != 0 && errno != EEXIST) ||
       stat(settings.logDir, &info) != 0 || !S_ISDIR(info.st_mode) || access(settings.logDir, W_OK) != 0){
      fprintf(stderr, "Cannot write frontend logs in %s\n", settings.logDir);
      return 1;
    }
  }

  const int listener = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
  const int reuse = 1;
  if(listener < 0 || setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0 ||
     bind(listener, reinterpret_cast<const sockaddr*>(&bindAddress), sizeof(bindAddress)) != 0 ||
     listen(listener, 16) != 0){
    perror("Frontend listener");
    if(listener >= 0){
      close(listener);
    }
    return 1;
  }
  std::signal(SIGINT, stop);
  std::signal(SIGTERM, stop);

  Service service;
  if(settings.lakeshore.host){
    for(unsigned i = 0; i < temperatureChannels; ++i){
      if(settings.channels[i]){
        service.snapshot.temperature[i].state = Unavailable;
      }
    }
  }
  if(settings.gauge.host){
    service.snapshot.pressure.state = Unavailable;
  }
  std::thread lake, gauge;
  int result = 0;
  try{
    if(settings.lakeshore.host){
      lake = std::thread(sample, std::ref(service), std::cref(settings), true);
    }
    if(settings.gauge.host){
      gauge = std::thread(sample, std::ref(service), std::cref(settings), false);
    }
    while(!interrupted){
      pollfd ready = {listener, POLLIN, 0};
      const int status = poll(&ready, 1, 250);
      if(status < 0 && errno != EINTR){
        perror("Frontend poll");
        result = 1;
        break;
      }
      if(status <= 0){
        continue;
      }
      const int client = accept4(listener, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
      if(client < 0){
        continue;
      }
      Snapshot snapshot;
      {
        std::lock_guard<std::mutex> lock(service.mutex);
        snapshot = service.snapshot;
      }
      reply(client, snapshot);
      close(client);
    }
  }catch(const std::system_error& error){
    fprintf(stderr, "Frontend service: %s\n", error.what());
    result = 1;
  }
  close(listener);
  {
    std::lock_guard<std::mutex> lock(service.mutex);
    service.stopping = true;
  }
  service.wakeup.notify_all();
  if(lake.joinable()){
    lake.join();
  }
  if(gauge.joinable()){
    gauge.join();
  }
  return result;
}
