#include "frontendWire.h"

#include <arpa/inet.h>
#include <poll.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>

namespace frontend {
namespace {
using Clock = std::chrono::steady_clock;
const char protocol[] = "PENFRONTEND1";
constexpr size_t maxReply = 512;

bool waitFor(int fd, short events, Clock::time_point deadline){
  for(;;){
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    if(remaining.count() <= 0){
      return false;
    }
    pollfd descriptor = {fd, events, 0};
    const int ready = poll(&descriptor, 1, static_cast<int>(remaining.count()));
    if(ready >= 0 || errno != EINTR){
      return ready > 0 && (descriptor.revents & events);
    }
  }
}

bool readReading(std::istream& input, Reading& reading, bool positive){
  int state;
  double value;
  if(!(input >> state >> value) || state < Disabled || state > Held ||
     !std::isfinite(value) || value < 0 || (positive && state >= Measured && value == 0) ||
     (state < Measured && value != 0)){
    return false;
  }
  reading.state = static_cast<State>(state);
  reading.value = value;
  return true;
}

bool decode(const std::string& line, Snapshot& result){
  std::istringstream input(line);
  input.imbue(std::locale::classic());
  std::string version;
  Snapshot decoded;
  if(!(input >> version) || version != protocol){
    return false;
  }
  for(auto& reading : decoded.temperature){
    if(!readReading(input, reading, true)){
      return false;
    }
  }
  if(!readReading(input, decoded.pressure, false) || !(input >> std::ws).eof()){
    return false;
  }
  result = decoded;
  return true;
}

void printReading(const char* label, const Reading& reading, const char* unit){
  if(reading.state == Disabled){
    return;
  }
  if(reading.state == Unavailable){
    printf("%s: unavailable\n", label);
    return;
  }
  printf("%s: %.9g %s%s\n", label, reading.value, unit, reading.state == Held ? " (Held)" : "");
}
}

bool address(const char* host, const char* port, sockaddr_in& result){
  char* end = nullptr;
  const long number = port ? strtol(port, &end, 10) : defaultPort;
  result = {};
  result.sin_family = AF_INET;
  if(!host || inet_pton(AF_INET, host, &result.sin_addr) != 1 ||
     (end && *end != '\0') || number < 1 || number > 65535){
    return false;
  }
  result.sin_port = htons(static_cast<uint16_t>(number));
  return true;
}

bool query(const sockaddr_in& server, Snapshot& result){
  const int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if(fd < 0){
    return false;
  }
  const auto deadline = Clock::now() + std::chrono::seconds(1);
  bool connected = connect(fd, reinterpret_cast<const sockaddr*>(&server), sizeof(server)) == 0;
  if(!connected && errno == EINPROGRESS && waitFor(fd, POLLOUT, deadline)){
    int error = 0;
    socklen_t size = sizeof(error);
    connected = getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && error == 0;
  }
  std::string line;
  bool received = false;
  while(connected && line.size() < maxReply && waitFor(fd, POLLIN, deadline)){
    char buffer[128];
    const ssize_t count = recv(fd, buffer, sizeof(buffer), 0);
    if(count <= 0){
      if(count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)){
        continue;
      }
      break;
    }
    line.append(buffer, static_cast<size_t>(count));
    const auto newline = line.find('\n');
    if(newline != std::string::npos){
      received = newline < maxReply && newline + 1 == line.size() && decode(line, result);
      break;
    }
  }
  close(fd);
  return received;
}

bool reply(int client, const Snapshot& snapshot){
  std::ostringstream text;
  text.imbue(std::locale::classic());
  text << protocol << std::setprecision(std::numeric_limits<double>::max_digits10);
  for(const auto& reading : snapshot.temperature){
    text << ' ' << reading.state << ' ' << reading.value;
  }
  text << ' ' << snapshot.pressure.state << ' ' << snapshot.pressure.value << '\n';
  const std::string line = text.str();
  const auto deadline = Clock::now() + std::chrono::seconds(1);
  size_t sent = 0;
  while(sent < line.size() && waitFor(client, POLLOUT, deadline)){
    const ssize_t count = send(client, line.data() + sent, line.size() - sent, MSG_NOSIGNAL | MSG_DONTWAIT);
    if(count > 0){
      sent += count;
    }else if(count == 0 || (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)){
      break;
    }
  }
  return sent == line.size();
}

void print(const Snapshot& snapshot){
  for(unsigned i = 0; i < snapshot.temperature.size(); ++i){
    char label[32];
    snprintf(label, sizeof(label), "Lake Shore Ch%u", i + 1);
    printReading(label, snapshot.temperature[i], "K");
  }
  printReading("Vacuum", snapshot.pressure, "Pa");
}
}
