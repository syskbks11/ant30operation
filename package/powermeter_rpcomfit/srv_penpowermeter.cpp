#include "penguin_power.h"
#include "powermeterWire.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <poll.h>
#include <thread>

static volatile sig_atomic_t exitRequested;

static void stopServer(int){
  exitRequested = 1;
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
  std::thread sampler([&]{
    while(!stopSampling){
      double dbm;
      latest.store(penguin_power_read(meter, dbm) && powerMeterValid(dbm) ? dbm : powerMeterInvalid);
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }
  });

  printf("Power meter listening on TCP %u\n", ntohs(address.sin_port));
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
