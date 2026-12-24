#include <chrono>
#include <cmath>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <sys/time.h> 
#include <ctype.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <stdint.h> // for uint8_t
#include <netinet/in.h> // sockaddr_in
#include <arpa/inet.h> // inet_addr

#include "penguin_power.h"

// initialization for FitProt
penguin_power_t* penguin_power_init(char* ipaddress, const unsigned int deviceid){

  in_addr address;
  if(!ipaddress || inet_pton(AF_INET, ipaddress, &address) != 1 || deviceid < 1 || deviceid > 7){
    return NULL;
  }
  penguin_power_t* ret = (penguin_power_t*)malloc(sizeof(penguin_power_t));
    if (!ret) {
        printf("Error: Failed to allocate memory for penguin_power_t\n");
        return NULL;
    }

  ret->pctrl = (rpcomfitctrl*)malloc(sizeof(rpcomfitctrl));
    if (!ret->pctrl) {
        printf("Error: Failed to allocate memory for rpcomfitctrl\n");
        free(ret);
        return NULL;
    }

  ret->pctrl->deviceid = deviceid;
  SocketOpen(ret->pctrl, ipaddress);
  if(ret->pctrl->socket < 0){
    free(ret->pctrl);
    free(ret);
    return NULL;
  }
  penguin_power_fitopen(ret);
  printf("Power meter RP-COM target %s (device ID %u, 9600 8N1).\n",
         ipaddress, deviceid);

  return ret;

}

unsigned int penguin_power_device_id(const char* value){
  char* end;
  const long id = strtol(value, &end, 10);
  return *end == '\0' && id >= 1 && id <= 7 ? static_cast<unsigned int>(id) : 0;
}

bool penguin_power_read(penguin_power_t* meter, double& dbm, const char** error){
  const auto fail = [error](const char* message){
    if(error){
      *error = message;
    }
    return false;
  };
  if(!meter || !meter->pctrl){
    return fail("RP-COM socket is unavailable");
  }
  auto* control = meter->pctrl;
  if(DataSendVerbose(control, "FETC?\r\n", 1, 0) != 0){
    return fail("could not send FETC? to RP-COM");
  }

  using Clock = std::chrono::steady_clock;
  const auto deadline = Clock::now() + std::chrono::seconds(1);
  constexpr size_t headerSize = sizeof(SVHEAD) + sizeof(STRMHEAD);
  const char* reason = "timed out waiting for an RP-COM reply to FETC?";
  for(;;){
    const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now());
    if(remaining.count() <= 0){
      return fail(reason);
    }
    pollfd descriptor = {control->socket, POLLIN, 0};
    const int ready = poll(&descriptor, 1, static_cast<int>(remaining.count()));
    if(ready < 0 && errno == EINTR){
      continue;
    }
    if(ready == 0){
      return fail(reason);
    }
    if(ready < 0 || !(descriptor.revents & POLLIN)){
      return fail("RP-COM socket is not readable");
    }
    unsigned char datagram[FIT_BUFFSIZE];
    sockaddr_in sender = {};
    socklen_t senderSize = sizeof(sender);
    const ssize_t count = recvfrom(control->socket, datagram, sizeof(datagram), MSG_DONTWAIT,
                                   reinterpret_cast<sockaddr*>(&sender), &senderSize);
    if(count < 0){
      if(errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK){
        continue;
      }
      return fail("could not receive data from RP-COM");
    }
    if(sender.sin_addr.s_addr != control->socketin.sin_addr.s_addr){
      continue;
    }
    reason = "received RP-COM packets without a valid measurement stream";
    if(count < static_cast<ssize_t>(headerSize)){
      continue;
    }
    SVHEAD header;
    STRMHEAD stream;
    memcpy(&header, datagram, sizeof(header));
    memcpy(&stream, datagram + sizeof(header), sizeof(stream));
    if(header.wSVHId != SV_ID || header.wSVHStatus != SV_OK ||
       (header.bSVHCommand & SV_COMMAND_MASK) != SV_DATA_STREAM ||
       stream.wSTRMSize == 0 || stream.wSTRMSize > static_cast<size_t>(count) - headerSize){
      continue;
    }

    char response[FIT_BUFFSIZE + 1] = {};
    memcpy(response, datagram + headerSize, stream.wSTRMSize);
    char* end;
    const double value = strtod(response, &end);
    if(end != response && std::isfinite(value)){
      while(isspace(static_cast<unsigned char>(*end))){
        ++end;
      }
      if(*end == '\0'){
        dbm = value;
        return true;
      }
    }
    reason = "RP-COM measurement stream did not contain a numeric FETC? reply";
  }
}

float get_power(penguin_power_t* meter){
  double dbm;
  return penguin_power_read(meter, dbm) ? static_cast<float>(dbm) : -1.0f;
}

void get_current_time(char *buffer, int size) {
    struct timeval tv;
    gettimeofday(&tv, NULL);  // 現在の時刻（秒＋マイクロ秒）

    struct tm *tm_info = localtime(&tv.tv_sec);

    strftime(buffer, size, "%Y%m%d%H%M%S", tm_info);
    int millisec = tv.tv_usec / 1000;  // マイクロ秒をミリ秒に変換

    snprintf(buffer + 14, size - 14, ".%03d", millisec);
}

void penguin_power_fitopen(penguin_power_t* ppenpwr){
    if (!ppenpwr || !ppenpwr->pctrl) {
        printf("Error: penguin_power_fitopen(); received NULL pointer.\n");
        return;
    }
  FitClose(ppenpwr->pctrl);
  ppenpwr->pctrl->strmoff = 0;
  // FIT encodes 8 data bits, no parity, and 1 stop bit as 0, 0, 0.
  FitOpen(ppenpwr->pctrl, 9600, 0, 0, 0);
}

void penguin_power_fitclose(penguin_power_t* ppenpwr){
  FitClose(ppenpwr->pctrl);
}

int penguin_power_end(penguin_power_t* ppenpwr){
  if(ppenpwr){
    penguin_power_fitclose(ppenpwr);
    SocketClose(ppenpwr->pctrl);
    free(ppenpwr->pctrl);
    free(ppenpwr);
  }
  return 0;
}

