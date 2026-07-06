#pragma once

#include <Arduino.h>

#include "devices.h"

namespace wol {

bool hasMac(const DeviceConfig &device);
bool sendWake(const DeviceConfig &device, const char *broadcastAddress = broadcastIp);

}  // namespace wol
