#include "signalgenStatus.h"

#include <arpa/inet.h>
#include <cstdio>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char** argv){
  const bool help = argc == 2 && std::strcmp(argv[1], "--help") == 0;
  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_port = htons(signalgenStatusPort);
  if(help || argc > 2 || inet_pton(AF_INET, argc == 2 ? argv[1] : "127.0.0.1", &address.sin_addr) != 1){
    std::fputs("Usage: cln_signalgen [SERVER_IPV4] (TCP 10015)\n", help ? stdout : stderr);
    return help ? 0 : 2;
  }

  const int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if(fd < 0){
    std::perror("Signal generator status socket");
    return 1;
  }
  const timeval timeout = {1, 0};
  SignalgenStatus status;
  const bool received = setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0 &&
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == 0 &&
    connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0 &&
    recv(fd, &status, sizeof(status), MSG_WAITALL) == sizeof(status) &&
    status.tag == signalgenStatusTag;
  close(fd);
  if(!received){
    std::fputs("Could not read status from srv_signalgen.\n", stderr);
    return 1;
  }

  return printSignalgenStatus(status) ? 0 : 1;
}
