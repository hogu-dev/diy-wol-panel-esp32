#pragma once

#include <Arduino.h>

namespace status_check {

struct PingState {
  bool inFlight = false;
  bool online = false;
  uint32_t lastReplyMs = 0;
  uint32_t lastCheckedMs = 0;
};

bool startPing(const IPAddress &ip, PingState *state, uint32_t timeoutMs = 1000);

}  // namespace status_check
