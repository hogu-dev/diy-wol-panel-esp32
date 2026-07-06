#include "status_check.h"

#include <WiFi.h>
#include <lwip/inet.h>
#include <lwip/ip_addr.h>
#include <ping/ping_sock.h>

namespace status_check {

namespace {

void onPingSuccess(esp_ping_handle_t handle, void *args) {
  auto *state = static_cast<PingState *>(args);
  uint32_t elapsed = 0;
  esp_ping_get_profile(handle, ESP_PING_PROF_TIMEGAP, &elapsed, sizeof(elapsed));
  state->online = true;
  state->lastReplyMs = elapsed;
}

void onPingTimeout(esp_ping_handle_t, void *args) {
  auto *state = static_cast<PingState *>(args);
  state->online = false;
}

void onPingEnd(esp_ping_handle_t handle, void *args) {
  auto *state = static_cast<PingState *>(args);
  state->inFlight = false;
  state->lastCheckedMs = millis();
  esp_ping_delete_session(handle);
}

}  // namespace

bool startPing(const IPAddress &ip, PingState *state, uint32_t timeoutMs) {
  if (state == nullptr || state->inFlight || WiFi.status() != WL_CONNECTED) {
    return false;
  }

  ip_addr_t target;
  IP_ADDR4(&target, ip[0], ip[1], ip[2], ip[3]);

  esp_ping_config_t config = ESP_PING_DEFAULT_CONFIG();
  config.count = 1;
  config.interval_ms = 100;
  config.timeout_ms = timeoutMs;
  config.target_addr = target;

  esp_ping_callbacks_t callbacks = {};
  callbacks.cb_args = state;
  callbacks.on_ping_success = onPingSuccess;
  callbacks.on_ping_timeout = onPingTimeout;
  callbacks.on_ping_end = onPingEnd;

  esp_ping_handle_t handle = nullptr;
  if (esp_ping_new_session(&config, &callbacks, &handle) != ESP_OK) {
    return false;
  }

  state->inFlight = true;
  state->online = false;
  state->lastCheckedMs = millis();

  if (esp_ping_start(handle) != ESP_OK) {
    state->inFlight = false;
    esp_ping_delete_session(handle);
    return false;
  }

  return true;
}

}  // namespace status_check
