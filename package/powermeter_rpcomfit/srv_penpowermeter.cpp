#include "penguin_power.h"
#include "powermeterWire.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <poll.h>
#include <sys/file.h>
#include <thread>

static volatile sig_atomic_t exitRequested;

static void stopServer(int){
  exitRequested = 1;
}

static void logMeasurement(const std::filesystem::path& directory, double dbm){
  char timestamp[32];
  get_current_time(timestamp, sizeof(timestamp));
  const auto path = directory / ("penguin-powermeter-" + std::string(timestamp, 8) + ".log");
  FILE* file = fopen(path.c_str(), "a");
  if(!file){
    fprintf(stderr, "Could not open power meter log %s: %s\n", path.c_str(), strerror(errno));
    return;
  }

  bool saved = false;
  if(flock(fileno(file), LOCK_EX) == 0 && fseek(file, 0, SEEK_END) == 0){
    const long size = ftell(file);
    saved = size >= 0 && (size > 0 || fputs("#date power[dBm]\n", file) >= 0) &&
            fprintf(file, "%s %.6f\n", timestamp, dbm) >= 0;
  }
  if(fclose(file) != 0 || !saved){
    fprintf(stderr, "Could not append power meter measurement to %s\n", path.c_str());
  }
}

int main(int argc, char** argv){
  if(argc == 2 && strcmp(argv[1], "--help") == 0){
    puts("Usage: srv_penpowermeter RPCOM_IPV4 DEVICE_ID [PORT [BIND_IPV4]]");
    return 0;
  }
  if(argc < 3 || argc > 5){
    fprintf(stderr, "Usage: srv_penpowermeter RPCOM_IPV4 DEVICE_ID [PORT [BIND_IPV4]]\n");
    return 1;
  }
  sockaddr_in address;
  if(!powerMeterAddress(argc == 5 ? argv[4] : "0.0.0.0", argc >= 4 ? argv[3] : nullptr, address)){
    fprintf(stderr, "Invalid bind address or port.\n");
    return 1;
  }

  std::error_code logError;
  const auto executable = std::filesystem::read_symlink("/proc/self/exe", logError);
  if(logError){
    fprintf(stderr, "Could not determine the server executable path: %s\n", logError.message().c_str());
    return 1;
  }
  const auto logDirectory = executable.parent_path().parent_path() / "log" / "powermeter";
  std::filesystem::create_directories(logDirectory, logError);
  if(logError){
    fprintf(stderr, "Could not create power meter log directory %s: %s\n",
            logDirectory.c_str(), logError.message().c_str());
    return 1;
  }

  const int listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  const int reuse = 1;
  if(listener < 0 ||
     setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0 ||
     bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
     listen(listener, 8) != 0){
    perror("Power meter listen");
    if(listener >= 0) close(listener);
    return 1;
  }
  penguin_power_t* meter = penguin_power_init(argv[1], penguin_power_device_id(argv[2]));
  if(!meter){
    fprintf(stderr, "Could not open the RP-COM power meter. Check the IPv4 address and device ID.\n");
    close(listener);
    return 1;
  }

  std::signal(SIGINT, stopServer);
  std::signal(SIGTERM, stopServer);
  std::atomic<bool> stopSampling{false};
  std::atomic<double> latest{powerMeterInvalid};
  bool firstSample = true;
  bool reopenMeter = false;
  using Clock = std::chrono::steady_clock;
  // As in the ACU, query the open serial port more often than its 1 s lifetime.
  constexpr auto sampleInterval = std::chrono::milliseconds(500);
  constexpr auto logInterval = std::chrono::seconds(1);
  auto nextSample = Clock::now();
  auto nextLog = nextSample;
  const auto sample = [&]{
    if(reopenMeter){
      penguin_power_fitopen(meter);
    }
    double dbm;
    const char* error = nullptr;
    const bool received = penguin_power_read(meter, dbm, &error);
    reopenMeter = !received;
    const bool measured = received && powerMeterValid(dbm);
    const bool wasMeasured = powerMeterValid(latest.exchange(measured ? dbm : powerMeterInvalid));
    if(firstSample || measured != wasMeasured){
      if(measured){
        fprintf(stderr, "Power meter measurement received: %.2f dBm.\n", dbm);
      }else{
        fprintf(stderr, "Power meter measurement unavailable: %s.\n",
                error ? error : "instrument returned the unavailable value");
      }
    }
    firstSample = false;
    if(measured && nextSample >= nextLog){
      logMeasurement(logDirectory, dbm);
      nextLog = nextSample + logInterval;
    }
  };

  // Attempt a reading before advertising the TCP service as ready.
  sample();
  std::thread sampler([&]{
    while(!stopSampling){
      nextSample = std::max(nextSample + sampleInterval, Clock::now());
      std::this_thread::sleep_until(nextSample);
      if(!stopSampling){
        sample();
      }
    }
  });

  printf("Power meter listening on TCP %u\n", ntohs(address.sin_port));
  printf("Power meter logs: %s\n", logDirectory.c_str());
  fflush(stdout);
  while(!exitRequested){
    pollfd descriptor = {listener, POLLIN, 0};
    const int ready = poll(&descriptor, 1, 250);
    if(ready < 0 && errno != EINTR){
      perror("Power meter poll");
      break;
    }
    if(ready > 0 && (descriptor.revents & POLLIN)){
      const int client = accept4(listener, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
      if(client >= 0){
        powerMeterReply(client, latest.load());
        close(client);
      }
    }
  }
  close(listener);
  stopSampling.store(true);
  sampler.join();
  penguin_power_end(meter);
  return 0;
}
