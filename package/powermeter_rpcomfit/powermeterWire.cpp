#include "powermeterWire.h"

#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
using Clock = std::chrono::steady_clock;
// srv_powermeter used the native long width of the host that built it.
struct Request32 { int32_t size; int32_t flag; };
struct Reply32 { int32_t size; int32_t reserved; double dbm; };
struct Request64 { int64_t size; int32_t flag; int32_t padding; };
struct Reply64 { int64_t size; int32_t reserved; int32_t padding; double dbm; };
static_assert(sizeof(Request32) == 8 && sizeof(Reply32) == 16, "Invalid 32-bit meter layout");
static_assert(sizeof(Request64) == 16 && sizeof(Reply64) == 24, "Invalid 64-bit meter layout");

bool waitFor(int socket, short events, Clock::time_point deadline){
  for(;;){
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    if(remaining.count() <= 0){
      return false;
    }
    pollfd descriptor = {socket, events, 0};
    const int ready = poll(&descriptor, 1, static_cast<int>(remaining.count()));
    if(ready >= 0 || errno != EINTR){
      return ready > 0 && (descriptor.revents & events) != 0;
    }
  }
}

bool transfer(int socket, void* buffer, size_t length, bool writing, Clock::time_point deadline){
  auto* bytes = static_cast<unsigned char*>(buffer);
  size_t done = 0;
  while(done < length && waitFor(socket, writing ? POLLOUT : POLLIN, deadline)){
    const ssize_t count = writing ? send(socket, bytes + done, length - done, MSG_NOSIGNAL)
                                  : recv(socket, bytes + done, length - done, 0);
    if(count > 0){
      done += count;
    }
    else if(count == 0 || (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)){
      return false;
    }
  }
  return done == length;
}

template<class Request, class Reply>
bool query(const sockaddr_in& address, double& dbm){
  const int socket = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if(socket < 0){
    return false;
  }
  const auto deadline = Clock::now() + std::chrono::seconds(1);
  bool connected = connect(socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0;
  if(!connected && errno == EINPROGRESS && waitFor(socket, POLLOUT, deadline)){
    int error = 0;
    socklen_t length = sizeof(error);
    connected = getsockopt(socket, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && error == 0;
  }

  Request request = {};
  request.size = sizeof(request);
  request.flag = 1;
  Reply reply = {};
  const bool received = connected &&
    transfer(socket, &request, sizeof(request), true, deadline) &&
    transfer(socket, &reply, sizeof(reply), false, deadline) && reply.size == sizeof(reply);
  close(socket);
  if(received){
    dbm = reply.dbm;
  }
  return received;
}

}

bool powerMeterAddress(const char* host, const char* configuredPort, sockaddr_in& address){
  char* end = nullptr;
  const long port = configuredPort ? strtol(configuredPort, &end, 10) : powerMeterDefaultPort;
  address = {};
  address.sin_family = AF_INET;
  if(!host || inet_pton(AF_INET, host, &address.sin_addr) != 1 ||
     port <= 0 || port > 65535 || (end && *end != '\0')){
    return false;
  }
  address.sin_port = htons(static_cast<uint16_t>(port));
  return true;
}

bool powerMeterValid(double dbm){
  return std::isfinite(dbm) && dbm != powerMeterInvalid;
}

bool powerMeterQuery(const sockaddr_in& address, bool& use64, double& dbm){
  const auto read32 = [&]{ return query<Request32, Reply32>(address, dbm); };
  const auto read64 = [&]{ return query<Request64, Reply64>(address, dbm); };
  if(use64 ? read64() : read32()){
    return true;
  }
  if(use64 ? read32() : read64()){
    use64 = !use64;
    return true;
  }
  return false;
}

bool powerMeterReply(int socket, double dbm){
  const auto deadline = Clock::now() + std::chrono::seconds(1);
  Request32 prefix = {};
  if(!transfer(socket, &prefix, sizeof(prefix), false, deadline)){
    return false;
  }
  if(prefix.size == sizeof(Request32) && prefix.flag == 1){
    Reply32 reply = {sizeof(reply), 0, dbm};
    return transfer(socket, &reply, sizeof(reply), true, deadline);
  }
  if(prefix.size == sizeof(Request64) && prefix.flag == 0){
    Request32 tail = {};
    if(transfer(socket, &tail, sizeof(tail), false, deadline) && tail.size == 1){
      Reply64 reply = {sizeof(reply), 0, 0, dbm};
      return transfer(socket, &reply, sizeof(reply), true, deadline);
    }
  }
  return false;
}
