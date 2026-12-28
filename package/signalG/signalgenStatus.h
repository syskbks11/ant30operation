#ifndef SIGNALGEN_STATUS_H
#define SIGNALGEN_STATUS_H

#include <cstdint>
#include <cmath>
#include <limits>
#include <netinet/in.h>

constexpr unsigned short signalgenControlPort = 10004;
constexpr unsigned short signalgenStatusPort = 10015;
constexpr unsigned short signalgenSettingsPort = 10016;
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

constexpr uint32_t signalgenSettingsTag = 0x31534753;  // SGS1
constexpr uint32_t signalgenSetFrequency = 1;
constexpr uint32_t signalgenSetPower = 2;
constexpr uint32_t signalgenRfOn = 4;
constexpr uint32_t signalgenRfOff = 8;
constexpr uint32_t signalgenRfMask = signalgenRfOn | signalgenRfOff;

struct SignalgenSettingsRequest {
  uint32_t tag = signalgenSettingsTag;
  uint32_t fields = 0;
  double frequencyGHz = 0;
  double powerDbm = 0;

  bool valid() const {
    return tag == signalgenSettingsTag && fields != 0 &&
      !(fields & ~(signalgenSetFrequency | signalgenSetPower | signalgenRfMask)) &&
      (fields & signalgenRfMask) != signalgenRfMask &&
      (!(fields & signalgenSetFrequency) ||
       (frequencyGHz > 0 && std::isfinite(frequencyGHz * 1.0e9))) &&
      (!(fields & signalgenSetPower) || std::isfinite(powerDbm));
  }
};

struct SignalgenSettingsReply {
  uint32_t tag = signalgenSettingsTag;
  uint32_t confirmed = 0;
  SignalgenStatus status;
};

static_assert(sizeof(SignalgenSettingsRequest) == 24 && sizeof(SignalgenSettingsReply) == 40,
              "Invalid signal generator settings layout");

bool querySignalgenStatus(const sockaddr_in& endpoint, SignalgenStatus& status);
bool requestSignalgenSettings(const SignalgenSettingsRequest& request, SignalgenSettingsReply& reply);
bool printSignalgenStatus(const SignalgenStatus& status, bool rfConfirmed = false);

#endif
