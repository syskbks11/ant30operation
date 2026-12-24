#include "signalgenStatus.h"

#include <cmath>
#include <cstdio>
#include <sys/socket.h>
#include <unistd.h>

bool querySignalgenStatus(const sockaddr_in& endpoint, SignalgenStatus& status){
  const int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  if(fd < 0){
    return false;
  }
  const timeval timeout = {1, 0};
  constexpr size_t requestSize = sizeof(signalgenStatusRequest) - 1;
  const bool received = setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0 &&
    connect(fd, reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) == 0 &&
    send(fd, signalgenStatusRequest, requestSize, 0) == static_cast<ssize_t>(requestSize) &&
    recv(fd, &status, sizeof(status), MSG_TRUNC) == static_cast<ssize_t>(sizeof(status)) &&
    status.tag == signalgenStatusTag;
  close(fd);
  return received;
}

bool printSignalgenStatus(const SignalgenStatus& status){
  if(status.simulated){
    std::puts("Signal generator simulation");
  }
  const bool hasFrequency = std::isfinite(status.frequencyGHz);
  const bool hasPower = std::isfinite(status.powerDbm);
  if(hasFrequency){
    std::printf("Frequency: %.10f GHz\n", status.frequencyGHz);
  }
  if(hasPower){
    std::printf("Power: %.2f dBm\n", status.powerDbm);
  }
  if(std::isfinite(status.rfCommand)){
    std::printf("Last RF command: %s\n", status.rfCommand == 1 ? "ON" : "OFF");
  }
  if(!hasFrequency && !hasPower){
    std::fputs("No frequency or power received yet.\n", stderr);
  }
  return hasFrequency || hasPower;
}
