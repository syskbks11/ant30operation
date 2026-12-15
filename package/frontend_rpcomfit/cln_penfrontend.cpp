#include "frontendWire.h"

#include <cstdio>
#include <cstring>

int main(int argc, char** argv){
  if(argc >= 2 && strcmp(argv[1], "--help") == 0){
    puts("Usage: cln_penfrontend [SERVER_IP [PORT]]");
    return 0;
  }
  sockaddr_in server;
  if(argc > 3 || !frontend::address(argc >= 2 ? argv[1] : "127.0.0.1", argc == 3 ? argv[2] : nullptr, server)){
    fputs("Usage: cln_penfrontend [SERVER_IP [PORT]]\n", stderr);
    return 2;
  }
  frontend::Snapshot snapshot;
  if(!frontend::query(server, snapshot)){
    fputs("Could not read a reply from srv_penfrontend.\n", stderr);
    return 1;
  }
  frontend::print(snapshot);
  return 0;
}
