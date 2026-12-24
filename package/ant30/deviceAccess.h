#ifndef ANT30_DEVICE_ACCESS_H
#define ANT30_DEVICE_ACCESS_H

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

// The process holds the Linux abstract socket name until it exits.
inline bool reserveDeviceAccess(const char* busyMessage){
  const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if(fd < 0){
    std::perror("Could not create the ant30 device access lock");
    return false;
  }

  constexpr char name[] = "\0ant30-device-access";
  sockaddr_un address = {};
  address.sun_family = AF_UNIX;
  std::memcpy(address.sun_path, name, sizeof(name) - 1);
  if(bind(fd, reinterpret_cast<const sockaddr*>(&address),
          offsetof(sockaddr_un, sun_path) + sizeof(name) - 1) == 0){
    return true;
  }

  if(errno == EADDRINUSE){
    std::fprintf(stderr, "%s\n", busyMessage);
  }else{
    std::perror("Could not acquire the ant30 device access lock");
  }
  close(fd);
  return false;
}

#endif
