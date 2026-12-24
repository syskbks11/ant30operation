#include "frontendWire.h"

#include <cstdio>
#include <cstring>

int main(int argc, char** argv){
  constexpr char serverPort[] = "10003";
  const bool help = argc == 2 && strcmp(argv[1], "--help") == 0;
  sockaddr_in server;
  if(help || argc > 2 || !frontend::address(argc == 2 ? argv[1] : "127.0.0.1", serverPort, server)){
    fprintf(help ? stdout : stderr, "Usage: cln_penfrontend [SERVER_IPV4] (TCP %s)\n", serverPort);
    return help ? 0 : 2;
  }
  frontend::Snapshot snapshot;
  if(!frontend::query(server, snapshot)){
    fputs("Could not read a reply from srv_penfrontend.\n", stderr);
    return 1;
  }
  frontend::print(snapshot);
  return 0;
}
