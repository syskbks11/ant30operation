#include "frontend.h"

#include <poll.h>
#include <chrono>
#include <cmath>

namespace frontend {
namespace {
bool endpoint(const char* host, const char* id, Endpoint& result){
  sockaddr_in parsed;
  const unsigned device = number(id, 7);
  if(!device || !address(host, nullptr, parsed) || parsed.sin_addr.s_addr == htonl(INADDR_ANY)){
    return false;
  }
  result.host = host;
  result.device = device;
  return true;
}

bool channelList(const char* text, Options& result){
  std::array<bool, temperatureChannels> selected = {};
  for(;;){
    const char* comma = strchr(text, ',');
    const std::string word(text, comma ? comma - text : strlen(text));
    const unsigned channel = number(word.c_str(), temperatureChannels);
    if(!channel || selected[channel - 1]){
      return false;
    }
    selected[channel - 1] = true;
    if(!comma){
      result.channels = selected;
      return true;
    }
    text = comma + 1;
  }
}
}

unsigned number(const char* text, unsigned maximum){
  if(!text || *text < '0' || *text > '9'){
    return 0;
  }
  char* end;
  const unsigned long value = strtoul(text, &end, 10);
  return *end == '\0' && value <= maximum ? static_cast<unsigned>(value) : 0;
}

bool options(int argc, char** argv, bool server, Options& result){
  for(int i = 1; i < argc; ++i){
    const std::string option = argv[i];
    if(option == "--lakeshore" || option == "--vacgauge"){
      Endpoint& destination = option == "--lakeshore" ? result.lakeshore : result.gauge;
      if(destination.host || i + 2 >= argc || !endpoint(argv[i + 1], argv[i + 2], destination)){
        return false;
      }
      i += 2;
    }else if(option == "--channels" && i + 1 < argc){
      if(!channelList(argv[++i], result)){
        return false;
      }
    }else if(option == "--gauge-channel" && i + 1 < argc){
      result.gaugeChannel = number(argv[++i], 2);
      if(!result.gaugeChannel){
        return false;
      }
    }else if(server && option == "--bind" && i + 1 < argc){
      result.bind = argv[++i];
    }else if(server && option == "--port" && i + 1 < argc){
      result.port = argv[++i];
    }else if(server && option == "--interval" && i + 1 < argc){
      result.interval = number(argv[++i], 86400);
      if(!result.interval){
        return false;
      }
    }else if(server && option == "--log-dir" && i + 1 < argc){
      result.logDir = argv[++i];
      if(!*result.logDir){
        return false;
      }
    }else if(server && option == "--no-log"){
      result.logDir = nullptr;
    }else if(!server && option == "--read-once"){
      continue;
    }else{
      return false;
    }
  }
  if(!result.lakeshore.host && !result.gauge.host){
    return false;
  }
  return !result.lakeshore.host || !result.gauge.host ||
         result.lakeshore.device != result.gauge.device ||
         strcmp(result.lakeshore.host, result.gauge.host) != 0;
}

void usage(const char* command, bool server){
  fprintf(stderr, "Usage: %s [--lakeshore IP DEVICE] [--vacgauge IP DEVICE]\n"
                  "  [--channels 1,2,3] [--gauge-channel 1]\n", command);
  if(server){
    fprintf(stderr, "  [--bind 127.0.0.1] [--port %u] [--interval SEC]\n"
                    "  [--log-dir frontend-log | --no-log]\n", defaultPort);
  }
}

Serial::Serial(Endpoint target, WORD parityMode) : endpoint(target), parity(parityMode){
  control.socket = -1;
}

Serial::~Serial(){
  disconnect();
}

void Serial::disconnect(){
  if(control.socket >= 0){
    FitClose(&control);
    SocketClose(&control);
    control.socket = -1;
  }
}

bool Serial::send(const char* command){
  if(control.socket < 0){
    char host[INET_ADDRSTRLEN];
    snprintf(host, sizeof(host), "%s", endpoint.host);
    control.deviceid = endpoint.device;
    SocketOpen(&control, host);
    if(control.socket < 0){
      return false;
    }
    // FIT encodings and baud rate from the corresponding u8 samples.
    FitOpen(&control, 9600, 0, parity, 0);
  }
  return DataSendVerbose(&control, command, 1, 0) == 0;
}

bool Serial::read(std::string& line){
  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::seconds(1);
  line.clear();
  while(line.size() < 128){
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    if(remaining.count() <= 0){
      break;
    }
    pollfd wait = {control.socket, POLLIN, 0};
    const int ready = poll(&wait, 1, static_cast<int>(remaining.count()));
    if(ready < 0 && errno == EINTR){
      continue;
    }
    if(ready <= 0 || !(wait.revents & POLLIN)){
      break;
    }
    unsigned char packet[FIT_BUFFSIZE];
    sockaddr_in from = {};
    socklen_t size = sizeof(from);
    const ssize_t count = recvfrom(control.socket, packet, sizeof(packet), MSG_DONTWAIT,
                                   reinterpret_cast<sockaddr*>(&from), &size);
    const size_t overhead = sizeof(SVHEAD) + sizeof(STRMHEAD);
    if(count < static_cast<ssize_t>(overhead) || from.sin_addr.s_addr != control.socketin.sin_addr.s_addr){
      continue;
    }
    SVHEAD header;
    STRMHEAD stream;
    memcpy(&header, packet, sizeof(header));
    memcpy(&stream, packet + sizeof(header), sizeof(stream));
    if(header.wSVHId != SV_ID || header.wSVHStatus != SV_OK ||
       (header.bSVHCommand & SV_COMMAND_MASK) != SV_DATA_STREAM || stream.wSTRMSize == 0 ||
       stream.wSTRMSize > static_cast<size_t>(count) - overhead){
      continue;
    }
    line.append(reinterpret_cast<const char*>(packet + overhead), stream.wSTRMSize);
    const auto eol = line.find('\n');
    if(eol != std::string::npos && eol < 128 && eol + 1 == line.size()){
      line.resize(eol);
      if(!line.empty() && line.back() == '\r'){
        line.pop_back();
      }
      return !line.empty() && line.find('\0') == std::string::npos;
    }
  }
  return false;
}

bool numberReply(const char* text, double& value){
  char* end;
  const double number = strtod(text, &end);
  if(end == text || !std::isfinite(number)){
    return false;
  }
  while(isspace(static_cast<unsigned char>(*end))){
    ++end;
  }
  if(*end != '\0'){
    return false;
  }
  value = number;
  return true;
}

void updateReading(Reading& reading, bool valid, double value){
  if(valid){
    reading.state = Measured;
    reading.value = value;
  }else{
    reading.state = reading.state >= Measured ? Held : Unavailable;
  }
}
}
