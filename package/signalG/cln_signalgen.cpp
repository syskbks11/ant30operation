#include "signalgenStatus.h"

#include <cstdio>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char** argv){
  if(argc != 1){
    const bool help = argc == 2 && std::strcmp(argv[1], "--help") == 0;
    std::fputs("Usage: cln_signalgen\nRead the local signal generator server's status.\n",
               help ? stdout : stderr);
    return help ? 0 : 2;
  }

  const int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if(fd < 0){
    std::perror("Signal generator status socket");
    return 1;
  }
  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = htons(signalgenStatusPort);
  const timeval timeout = {1, 0};
  SignalgenStatus status;
  const bool received = setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0 &&
    connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0 &&
    recv(fd, &status, sizeof(status), MSG_WAITALL) == sizeof(status) &&
    status.tag == signalgenStatusTag;
  close(fd);
  if(!received){
    std::fputs("Could not read status from the local srv_signalgen.\n", stderr);
    return 1;
  }

  return printSignalgenStatus(status) ? 0 : 1;
}
