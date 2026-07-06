#pragma once

#include <stdint.h>

struct DeviceConfig {
  const char *name;
  const char *ip;
  uint8_t mac[6];
  uint16_t wolPort;
};

// Copy this file to include/devices.h and fill in each wired MAC address.
static DeviceConfig devices[] = {
    {"desktop", "192.168.1.20", {0x02, 0x00, 0x00, 0x00, 0x00, 0x20}, 7},
    {"server", "192.168.1.30", {0x02, 0x00, 0x00, 0x00, 0x00, 0x30}, 7},
    {"nas", "192.168.1.40", {0x02, 0x00, 0x00, 0x00, 0x00, 0x40}, 7},
};

static constexpr uint8_t deviceCount = sizeof(devices) / sizeof(devices[0]);
static constexpr const char *broadcastIp = "192.168.1.255";
