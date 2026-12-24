#ifndef SIGNALGEN_STATUS_H
#define SIGNALGEN_STATUS_H

#include <cstdint>
#include <limits>
#include <netinet/in.h>

constexpr unsigned short signalgenControlPort = 10004;
constexpr unsigned short signalgenStatusPort = 10015;
constexpr uint32_t signalgenStatusTag = 0x314753;  // SG1
constexpr char signalgenStatusRequest[] = "SG1?";

struct SignalgenStatus {
  double frequencyGHz = std::numeric_limits<double>::quiet_NaN();
  double powerDbm = std::numeric_limits<double>::quiet_NaN();
  double rfCommand = std::numeric_limits<double>::quiet_NaN();
  uint32_t tag = signalgenStatusTag;
  uint32_t simulated = 0;
};

static_assert(sizeof(SignalgenStatus) == 32, "Invalid signal generator status layout");

bool querySignalgenStatus(const sockaddr_in& endpoint, SignalgenStatus& status);
bool printSignalgenStatus(const SignalgenStatus& status);

#endif
