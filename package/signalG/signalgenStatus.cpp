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

bool requestSignalgenSettings(const SignalgenSettingsRequest& request, SignalgenSettingsReply& reply){
  if(!request.valid()){
    return false;
  }
  const int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if(fd < 0){
    return false;
  }

  sockaddr_in endpoint = {};
  endpoint.sin_family = AF_INET;
  endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  endpoint.sin_port = htons(signalgenSettingsPort);
  const timeval timeout = {60, 0};
  const bool received = setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0 &&
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == 0 &&
    connect(fd, reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) == 0 &&
    send(fd, &request, sizeof(request), MSG_NOSIGNAL) == sizeof(request) &&
    recv(fd, &reply, sizeof(reply), MSG_WAITALL) == sizeof(reply) &&
    reply.tag == signalgenSettingsTag && reply.status.tag == signalgenStatusTag;
  close(fd);
  return received;
}

bool printSignalgenStatus(const SignalgenStatus& status, bool rfConfirmed){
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
  const bool hasRf = std::isfinite(status.rfCommand);
  if(hasRf){
    std::printf("%s: %s\n", rfConfirmed ? "RF output (confirmed)" : "Last RF command",
                status.rfCommand == 1 ? "ON" : "OFF");
  }
  if(!hasFrequency && !hasPower && !hasRf){
    std::fputs("No frequency or power received yet.\n", stderr);
  }
  return hasFrequency || hasPower || hasRf;
}
