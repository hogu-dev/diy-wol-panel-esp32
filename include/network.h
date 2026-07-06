#pragma once

#include <Arduino.h>

namespace network {

enum class TcpCheckStatus {
  connected,
  missingCredentials,
  wifiFailed,
  dnsFailed,
  connectFailed
};

struct TcpCheckResult {
  TcpCheckStatus status;
  IPAddress resolvedIp;
  unsigned long elapsedMs;
};

bool hasCredentials();
bool connect(unsigned long timeoutMs = 15000);
bool tcpCheck(const char *host, uint16_t port, unsigned long timeoutMs = 3000);
TcpCheckResult tcpCheckDetailed(const char *host, uint16_t port, unsigned long timeoutMs = 3000);
const char *tcpCheckStatusName(TcpCheckStatus status);
void printStatus(Stream &out);

}  // namespace network
