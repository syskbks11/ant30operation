#include "powermeterWire.h"

#include <cstdio>
#include <cstring>

static void printUsage(FILE* stream){
  fprintf(stream, "Usage: cln_powermeter [SERVER_IPV4] (TCP %d)\n", powerMeterDefaultPort);
}

int main(int argc, char** argv){
  if(argc == 2 && std::strcmp(argv[1], "--help") == 0){
    printUsage(stdout);
    return 0;
  }
  sockaddr_in address;
  if(argc > 2 || !powerMeterAddress(argc == 2 ? argv[1] : "127.0.0.1", nullptr, address)){
    printUsage(stderr);
    return 2;
  }
  bool use64 = false;
  double dbm;
  if(!powerMeterQuery(address, use64, dbm)){
    fprintf(stderr, "Could not receive a reply from srv_penpowermeter.\n");
    return 1;
  }
  if(!powerMeterValid(dbm)){
    fprintf(stderr, "Power meter measurement unavailable.\n");
    return 1;
  }
  printf("%.2f dBm\n", dbm);
  return 0;
}
