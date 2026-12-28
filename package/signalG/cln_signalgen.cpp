#include "signalgenStatus.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <getopt.h>
#include <netinet/in.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

static void usage(FILE* output){
  std::fputs("Usage: cln_signalgen [SERVER_IPV4] [--set-freq-ghz GHz] [--set-power-dbm dBm] [--set-rf on|off]\n"
             "Status uses TCP 10015. Settings use loopback TCP 10016 on the server host.\n", output);
}

static bool parseNumber(const char* input, double& value){
  char* end;
  errno = 0;
  value = std::strtod(input, &end);
  return end != input && *end == '\0' && errno != ERANGE && std::isfinite(value);
}

int main(int argc, char** argv){
  const option options[] = {
    {"set-freq-ghz", required_argument, nullptr, 'f'},
    {"set-power-dbm", required_argument, nullptr, 'p'},
    {"set-rf", required_argument, nullptr, 'r'},
    {"help", no_argument, nullptr, 'h'},
    {nullptr, 0, nullptr, 0}
  };
  SignalgenSettingsRequest request;
  int opt;
  while((opt = getopt_long(argc, argv, "", options, nullptr)) != -1){
    switch(opt){
      case 'f':
        request.fields |= signalgenSetFrequency;
        if(parseNumber(optarg, request.frequencyGHz) && request.frequencyGHz > 0 &&
           std::isfinite(request.frequencyGHz * 1.0e9)){
          break;
        }
        std::fputs("--set-freq-ghz requires a positive frequency.\n", stderr);
        return 2;
      case 'p':
        request.fields |= signalgenSetPower;
        if(parseNumber(optarg, request.powerDbm)){
          break;
        }
        std::fputs("--set-power-dbm requires a finite power level.\n", stderr);
        return 2;
      case 'r':
        if(strcasecmp(optarg, "on") == 0){
          request.fields |= signalgenRfOn;
        }else if(strcasecmp(optarg, "off") == 0){
          request.fields |= signalgenRfOff;
        }else{
          std::fputs("--set-rf requires on or off.\n", stderr);
          return 2;
        }
        if((request.fields & signalgenRfMask) == signalgenRfMask){
          std::fputs("Specify one RF output state per request.\n", stderr);
          return 2;
        }
        break;
      case 'h':
        usage(stdout);
        return 0;
      default:
        usage(stderr);
        return 2;
    }
  }

  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_port = htons(signalgenStatusPort);
  if(argc - optind > 1 || inet_pton(AF_INET, optind < argc ? argv[optind] : "127.0.0.1", &address.sin_addr) != 1){
    usage(stderr);
    return 2;
  }
  if(request.fields && address.sin_addr.s_addr != htonl(INADDR_LOOPBACK)){
    std::fputs("For settings, run cln_signalgen on the server host with 127.0.0.1 or omit SERVER_IPV4.\n", stderr);
    return 2;
  }

  if(request.fields){
    SignalgenSettingsReply reply;
    if(!requestSignalgenSettings(request, reply)){
      std::fputs("Could not get a settings reply from srv_signalgen (TCP 10016).\n", stderr);
      return 1;
    }
    printSignalgenStatus(reply.status, (reply.confirmed & signalgenRfMask) != 0);
    if((request.fields & signalgenSetFrequency) && !(reply.confirmed & signalgenSetFrequency)){
      std::fputs("Requested frequency could not be confirmed.\n", stderr);
    }
    if((request.fields & signalgenSetPower) && !(reply.confirmed & signalgenSetPower)){
      std::fputs("Requested power could not be confirmed.\n", stderr);
    }
    if((request.fields & signalgenRfMask) && !(reply.confirmed & signalgenRfMask)){
      std::fputs("Requested RF output state could not be confirmed.\n", stderr);
    }
    return reply.confirmed == request.fields ? 0 : 1;
  }

  const int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if(fd < 0){
    std::perror("Signal generator socket");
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
