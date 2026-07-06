#include "wol.h"

#include <WiFi.h>
#include <WiFiUdp.h>

namespace wol {
namespace {

}  // namespace

bool hasMac(const DeviceConfig &device) {
  for (uint8_t value : device.mac) {
    if (value != 0x00) {
      return true;
    }
  }
  return false;
}

bool sendWake(const DeviceConfig &device, const char *broadcastAddress) {
  if (WiFi.status() != WL_CONNECTED || !hasMac(device)) {
    return false;
  }

  IPAddress broadcast;
  if (!broadcast.fromString(broadcastAddress)) {
    return false;
  }

  uint8_t packet[102];
  memset(packet, 0xFF, 6);
  for (uint8_t repeat = 0; repeat < 16; ++repeat) {
    memcpy(packet + 6 + repeat * 6, device.mac, 6);
  }

  WiFiUDP udp;
  udp.begin(device.wolPort);

  bool ok = true;
  for (uint8_t i = 0; i < 3; ++i) {
    ok = ok && udp.beginPacket(broadcast, device.wolPort);
    ok = ok && udp.write(packet, sizeof(packet)) == sizeof(packet);
    ok = ok && udp.endPacket();
    delay(100);
  }

  udp.stop();
  return ok;
}

}  // namespace wol
