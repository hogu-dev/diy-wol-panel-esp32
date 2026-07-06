#include "network.h"

#include <WiFi.h>

#if __has_include("secrets.h")
#include "secrets.h"
#define WOL_PANEL_HAS_SECRETS 1
#else
#define WOL_PANEL_HAS_SECRETS 0
#endif

namespace network {
namespace {

#if WOL_PANEL_HAS_SECRETS
constexpr const char *ssid = WIFI_SSID;
constexpr const char *password = WIFI_PASSWORD;
#else
constexpr const char *ssid = "";
constexpr const char *password = "";
#endif

const char *statusName(wl_status_t status) {
  switch (status) {
    case WL_IDLE_STATUS:
      return "IDLE";
    case WL_NO_SSID_AVAIL:
      return "NO_SSID";
    case WL_SCAN_COMPLETED:
      return "SCAN_COMPLETED";
    case WL_CONNECTED:
      return "CONNECTED";
    case WL_CONNECT_FAILED:
      return "CONNECT_FAILED";
    case WL_CONNECTION_LOST:
      return "CONNECTION_LOST";
    case WL_DISCONNECTED:
      return "DISCONNECTED";
    default:
      return "UNKNOWN";
  }
}

}  // namespace

bool hasCredentials() {
  return WOL_PANEL_HAS_SECRETS && ssid[0] != '\0';
}

bool connect(unsigned long timeoutMs) {
  if (!hasCredentials()) {
    return false;
  }

  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  const unsigned long startedAt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startedAt < timeoutMs) {
    delay(250);
  }

  return WiFi.status() == WL_CONNECTED;
}

bool tcpCheck(const char *host, uint16_t port, unsigned long timeoutMs) {
  return tcpCheckDetailed(host, port, timeoutMs).status == TcpCheckStatus::connected;
}

TcpCheckResult tcpCheckDetailed(const char *host, uint16_t port, unsigned long timeoutMs) {
  TcpCheckResult result = {TcpCheckStatus::connectFailed, IPAddress(), 0};
  const unsigned long startedAt = millis();

  if (!hasCredentials()) {
    result.status = TcpCheckStatus::missingCredentials;
    result.elapsedMs = millis() - startedAt;
    return result;
  }

  if (WiFi.status() != WL_CONNECTED && !connect()) {
    result.status = TcpCheckStatus::wifiFailed;
    result.elapsedMs = millis() - startedAt;
    return result;
  }

  IPAddress remoteIp;
  if (!remoteIp.fromString(host) && WiFi.hostByName(host, remoteIp) != 1) {
    result.status = TcpCheckStatus::dnsFailed;
    result.elapsedMs = millis() - startedAt;
    return result;
  }

  WiFiClient client;
  client.setTimeout(timeoutMs / 1000);
  const bool connected = client.connect(remoteIp, port, timeoutMs);
  client.stop();

  result.status = connected ? TcpCheckStatus::connected : TcpCheckStatus::connectFailed;
  result.resolvedIp = remoteIp;
  result.elapsedMs = millis() - startedAt;
  return result;
}

const char *tcpCheckStatusName(TcpCheckStatus status) {
  switch (status) {
    case TcpCheckStatus::connected:
      return "connected";
    case TcpCheckStatus::missingCredentials:
      return "missing Wi-Fi credentials";
    case TcpCheckStatus::wifiFailed:
      return "Wi-Fi connection failed";
    case TcpCheckStatus::dnsFailed:
      return "DNS lookup failed";
    case TcpCheckStatus::connectFailed:
      return "TCP connection failed";
    default:
      return "unknown";
  }
}

void printStatus(Stream &out) {
  out.print("Wi-Fi credentials: ");
  out.println(hasCredentials() ? "configured" : "missing include/secrets.h");

  out.print("Wi-Fi status: ");
  out.println(statusName(WiFi.status()));

  if (WiFi.status() == WL_CONNECTED) {
    out.print("SSID: ");
    out.println(WiFi.SSID());
    out.print("IP: ");
    out.println(WiFi.localIP());
    out.print("Gateway: ");
    out.println(WiFi.gatewayIP());
    out.print("Subnet: ");
    out.println(WiFi.subnetMask());
    out.print("DNS: ");
    out.println(WiFi.dnsIP());
    out.print("RSSI: ");
    out.print(WiFi.RSSI());
    out.println(" dBm");
  }
}

}  // namespace network
