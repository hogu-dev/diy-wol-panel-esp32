#include "ui.h"

#include <Arduino.h>
#include <WiFi.h>
#include <ctype.h>
#include <lvgl.h>
#include <string.h>
#include <time.h>

#include "devices.h"
#include "network.h"
#include "panel_driver.h"
#include "status_check.h"
#include "wol.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif

extern "C" {
LV_FONT_DECLARE(font_orbitron_24)
LV_FONT_DECLARE(font_orbitron_34)
LV_FONT_DECLARE(font_orbitron_136)
}

#ifndef TIME_ZONE
#define TIME_ZONE "PST8PDT,M3.2.0,M11.1.0"
#endif

namespace ui {
namespace {

constexpr uint32_t idleSleepMs = 15UL * 60UL * 1000UL;
constexpr uint32_t clockRefreshMs = 1000;
constexpr uint32_t networkRefreshMs = 5000;
constexpr uint32_t deviceStatusRefreshMs = 5UL * 60UL * 1000UL;
constexpr uint32_t statusPollMs = deviceStatusRefreshMs / deviceCount;
constexpr uint8_t awakeBacklight = 255;
constexpr uint8_t dimClockBacklight = 24;

lv_display_t *display;
lv_indev_t *touchInput;
lv_obj_t *wifiLabel;
lv_obj_t *ipLabel;
lv_obj_t *consoleLabel;
lv_obj_t *clockLabel;
lv_obj_t *sleepOverlay;
lv_obj_t *sleepClockLabel;
lv_obj_t *timeAlwaysSwitch;
lv_obj_t *statusDots[deviceCount];
status_check::PingState pingStates[deviceCount];
IPAddress deviceIps[deviceCount];
uint32_t lastTickMs;
uint32_t lastInteractionMs;
uint32_t lastClockUpdateMs;
uint32_t lastNetworkUpdateMs;
uint32_t lastStatusPollMs;
uint8_t nextPollDevice;
bool sleeping;
bool timeAlwaysOn;
bool clockConfigured;
bool autoConnectPending;
char consoleLines[3][84] = {"--:-- ready", "", ""};

alignas(4) lv_color_t drawBuffer[panel_driver::width * 40];

lv_obj_t *makeLabel(lv_obj_t *parent, const char *text, uint32_t color) {
  lv_obj_t *label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  return label;
}

void setFont(lv_obj_t *obj, const lv_font_t *font) {
  lv_obj_set_style_text_font(obj, font, 0);
}

void setPillStyle(lv_obj_t *obj, uint32_t bg, uint32_t fg = 0x12091f) {
  lv_obj_set_style_bg_color(obj, lv_color_hex(bg), 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_text_color(obj, lv_color_hex(fg), 0);
  lv_obj_set_style_radius(obj, 8, 0);
  lv_obj_set_style_pad_left(obj, 12, 0);
  lv_obj_set_style_pad_right(obj, 12, 0);
  lv_obj_set_style_pad_top(obj, 6, 0);
  lv_obj_set_style_pad_bottom(obj, 6, 0);
}

void setDotColor(lv_obj_t *dot, uint32_t color) {
  lv_obj_set_style_bg_color(dot, lv_color_hex(color), 0);
  lv_obj_set_style_border_color(dot, lv_color_hex(0xf8e9ff), 0);
  lv_obj_set_style_border_width(dot, 1, 0);
  lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
}

lv_obj_t *makePanel(lv_obj_t *parent, int32_t width, int32_t height, uint32_t border) {
  lv_obj_t *panel = lv_obj_create(parent);
  lv_obj_set_size(panel, width, height);
  lv_obj_set_style_bg_color(panel, lv_color_hex(0x190b2f), 0);
  lv_obj_set_style_border_color(panel, lv_color_hex(border), 0);
  lv_obj_set_style_border_width(panel, 2, 0);
  lv_obj_set_style_radius(panel, 8, 0);
  lv_obj_set_style_pad_all(panel, 16, 0);
  lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(panel, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  return panel;
}

void markInteraction() {
  lastInteractionMs = millis();
}

void configureClockIfNeeded() {
  if (clockConfigured || WiFi.status() != WL_CONNECTED) {
    return;
  }

  configTzTime(TIME_ZONE, "pool.ntp.org", "time.nist.gov");
  clockConfigured = true;
}

void updateClockLabel() {
  char text[40];
  const time_t now = time(nullptr);

  if (now < 1700000000) {
    snprintf(text, sizeof(text), "--:--  NTP pending");
  } else {
    struct tm localTime;
    localtime_r(&now, &localTime);
    strftime(text, sizeof(text), "%I:%M %p", &localTime);
  }

  lv_label_set_text(clockLabel, text);
}

void updateSleepClockLabel() {
  char text[24];
  const time_t now = time(nullptr);

  if (now < 1700000000) {
    snprintf(text, sizeof(text), "--:--");
  } else {
    struct tm localTime;
    localtime_r(&now, &localTime);
    strftime(text, sizeof(text), "%I:%M\n%p", &localTime);
  }

  lv_label_set_text(sleepClockLabel, text);
  lv_obj_center(sleepClockLabel);
}

void updateNetworkLabels() {
  if (WiFi.status() == WL_CONNECTED) {
    static char ipText[96];
    lv_label_set_text(wifiLabel, "ONLINE");
    setPillStyle(wifiLabel, 0x22f2ff);
    snprintf(ipText, sizeof(ipText), "%s  RSSI %d dBm",
             WiFi.localIP().toString().c_str(), WiFi.RSSI());
    lv_label_set_text(ipLabel, ipText);
    lv_obj_align(wifiLabel, LV_ALIGN_TOP_LEFT, 210, 18);
    lv_obj_align(ipLabel, LV_ALIGN_BOTTOM_LEFT, 34, -28);
    configureClockIfNeeded();
  } else {
    lv_label_set_text(wifiLabel, "OFFLINE");
    setPillStyle(wifiLabel, 0xffd166);
    lv_label_set_text(ipLabel, "Wi-Fi pending");
    lv_obj_align(wifiLabel, LV_ALIGN_TOP_LEFT, 210, 18);
    lv_obj_align(ipLabel, LV_ALIGN_BOTTOM_LEFT, 34, -28);
  }
}

void onAnyTouch(lv_event_t *) {
  markInteraction();
}

lv_obj_t *makeButton(lv_obj_t *parent, const char *text, uint32_t color) {
  lv_obj_t *button = lv_button_create(parent);
  lv_obj_set_size(button, 220, 88);
  lv_obj_set_style_bg_color(button, lv_color_hex(color), 0);
  lv_obj_set_style_text_color(button, lv_color_hex(0x12091f), 0);
  lv_obj_set_style_radius(button, 8, 0);
  lv_obj_set_style_shadow_width(button, 18, 0);
  lv_obj_set_style_shadow_color(button, lv_color_hex(color), 0);
  lv_obj_add_event_cb(button, onAnyTouch, LV_EVENT_PRESSED, nullptr);

  lv_obj_t *label = lv_label_create(button);
  lv_label_set_text(label, text);
  setFont(label, &font_orbitron_24);
  lv_obj_align(label, LV_ALIGN_CENTER, 0, -7);

  return button;
}

void toUpperLabel(const char *source, char *target, size_t targetSize) {
  if (targetSize == 0) {
    return;
  }

  size_t i = 0;
  for (; source[i] != '\0' && i + 1 < targetSize; ++i) {
    target[i] = static_cast<char>(toupper(static_cast<unsigned char>(source[i])));
  }
  target[i] = '\0';
}

lv_obj_t *makeDeviceButton(lv_obj_t *parent, uint8_t index, uint32_t color) {
  char label[32];
  toUpperLabel(devices[index].name, label, sizeof(label));
  lv_obj_t *button = makeButton(parent, label, color);

  lv_obj_t *dot = lv_obj_create(button);
  lv_obj_set_size(dot, 12, 12);
  lv_obj_align(dot, LV_ALIGN_BOTTOM_LEFT, 14, -14);
  lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
  setDotColor(dot, 0xff3333);
  lv_obj_move_foreground(dot);
  statusDots[index] = dot;

  return button;
}

void redrawConsole() {
  if (consoleLabel == nullptr) {
    return;
  }

  static char text[280];
  snprintf(text, sizeof(text), "> %s\n> %s\n> %s", consoleLines[0], consoleLines[1], consoleLines[2]);
  lv_label_set_text(consoleLabel, text);
}

void formatLogTime(char *buffer, size_t size) {
  const time_t now = time(nullptr);
  if (now >= 1700000000) {
    struct tm localTime;
    localtime_r(&now, &localTime);
    strftime(buffer, size, "%H:%M", &localTime);
    return;
  }

  const uint32_t uptimeSeconds = millis() / 1000;
  snprintf(buffer, size, "%02lu:%02lu", (uptimeSeconds / 60) % 100UL, uptimeSeconds % 60UL);
}

void logAction(const char *text) {
  strncpy(consoleLines[2], consoleLines[1], sizeof(consoleLines[2]) - 1);
  consoleLines[2][sizeof(consoleLines[2]) - 1] = '\0';
  strncpy(consoleLines[1], consoleLines[0], sizeof(consoleLines[1]) - 1);
  consoleLines[1][sizeof(consoleLines[1]) - 1] = '\0';

  char stamp[8];
  formatLogTime(stamp, sizeof(stamp));
  snprintf(consoleLines[0], sizeof(consoleLines[0]), "%s %s", stamp, text);
  Serial.println(consoleLines[0]);

  redrawConsole();
}

void onWifiClicked(lv_event_t *) {
  markInteraction();
  logAction("wifi connect");
  lv_refr_now(nullptr);

  const bool ok = network::connect();
  logAction(ok ? "wifi connected" : "wifi failed");
  updateNetworkLabels();
}

void onWakeClicked(lv_event_t *event) {
  markInteraction();
  auto index = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(event)));
  static char text[80];

  if (!wol::hasMac(devices[index])) {
    snprintf(text, sizeof(text), "%s MAC missing. Wake not sent.", devices[index].name);
    logAction(text);
    return;
  }

  snprintf(text, sizeof(text), "wol %s", devices[index].name);
  logAction(text);
  const bool ok = wol::sendWake(devices[index]);
  snprintf(text, sizeof(text), "%s wake %s.", devices[index].name, ok ? "sent" : "failed");
  logAction(text);
}

void onRefreshClicked(lv_event_t *) {
  markInteraction();
  logAction("check network/status");
  updateNetworkLabels();
  updateClockLabel();
  logAction(WiFi.status() == WL_CONNECTED ? "check complete" : "wifi offline");
}

void onTimeAlwaysChanged(lv_event_t *event) {
  markInteraction();
  lv_obj_t *target = static_cast<lv_obj_t *>(lv_event_get_target(event));
  timeAlwaysOn = lv_obj_has_state(target, LV_STATE_CHECKED);
  logAction(timeAlwaysOn ? "time always on" : "normal sleep");
}

void enterSleep() {
  if (sleeping) {
    return;
  }

  sleeping = true;
  lv_obj_clear_flag(sleepOverlay, LV_OBJ_FLAG_HIDDEN);
  if (timeAlwaysOn) {
    updateSleepClockLabel();
    lv_obj_clear_flag(sleepClockLabel, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(sleepClockLabel, LV_OBJ_FLAG_HIDDEN);
  }
  lv_refr_now(nullptr);
  panel_driver::setBacklightBrightness(timeAlwaysOn ? dimClockBacklight : 0);
}

void wakeFromSleep() {
  if (!sleeping) {
    return;
  }

  panel_driver::setBacklightBrightness(awakeBacklight);
  lv_obj_add_flag(sleepOverlay, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(sleepClockLabel, LV_OBJ_FLAG_HIDDEN);
  sleeping = false;
  markInteraction();
  logAction("touch wake");
}

void onSleepOverlayClicked(lv_event_t *) {
  wakeFromSleep();
}

void buildGrid(lv_obj_t *screen) {
  static lv_point_precise_t horizon[] = {{0, 372}, {800, 372}};
  static lv_point_precise_t line1[] = {{60, 480}, {310, 372}};
  static lv_point_precise_t line2[] = {{240, 480}, {370, 372}};
  static lv_point_precise_t line3[] = {{400, 480}, {400, 372}};
  static lv_point_precise_t line4[] = {{560, 480}, {430, 372}};
  static lv_point_precise_t line5[] = {{740, 480}, {490, 372}};
  static lv_point_precise_t h1[] = {{0, 408}, {800, 408}};
  static lv_point_precise_t h2[] = {{0, 438}, {800, 438}};
  static lv_point_precise_t h3[] = {{0, 462}, {800, 462}};
  static lv_point_precise_t *lines[] = {horizon, line1, line2, line3, line4, line5, h1, h2, h3};
  static uint8_t counts[] = {2, 2, 2, 2, 2, 2, 2, 2, 2};

  for (uint8_t i = 0; i < sizeof(lines) / sizeof(lines[0]); ++i) {
    lv_obj_t *line = lv_line_create(screen);
    lv_line_set_points(line, lines[i], counts[i]);
    lv_obj_set_style_line_color(line, lv_color_hex(0x5521a8), 0);
    lv_obj_set_style_line_width(line, 1, 0);
    lv_obj_set_style_opa(line, LV_OPA_50, 0);
  }
}

void buildScreen() {
  lv_obj_t *screen = lv_screen_active();
  lv_obj_set_style_bg_color(screen, lv_color_hex(0x12091f), 0);
  lv_obj_set_style_text_color(screen, lv_color_hex(0xf8e9ff), 0);
  buildGrid(screen);

  lv_obj_t *title = makeLabel(screen, "WOL PANEL", 0xff2e88);
  setFont(title, &font_orbitron_24);
  lv_obj_align(title, LV_ALIGN_TOP_LEFT, 28, 20);

  wifiLabel = lv_label_create(screen);
  lv_label_set_text(wifiLabel, "OFFLINE");
  setPillStyle(wifiLabel, 0xffd166);
  lv_obj_align(wifiLabel, LV_ALIGN_TOP_LEFT, 210, 18);

  lv_obj_t *subtitle = makeLabel(screen, "SYNTHWAVE LAN PANEL", 0x22f2ff);
  lv_obj_align(subtitle, LV_ALIGN_TOP_LEFT, 28, 44);

  clockLabel = makeLabel(screen, "--:--", 0x22f2ff);
  setFont(clockLabel, &font_orbitron_34);
  lv_obj_align(clockLabel, LV_ALIGN_TOP_RIGHT, -28, 18);

  lv_obj_t *serverButton = makeDeviceButton(screen, 0, 0xff2e88);
  lv_obj_add_event_cb(serverButton, onWakeClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(0));
  lv_obj_align(serverButton, LV_ALIGN_TOP_LEFT, 32, 82);

  lv_obj_t *desktopButton = makeDeviceButton(screen, 1, 0x22f2ff);
  lv_obj_add_event_cb(desktopButton, onWakeClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(1));
  lv_obj_align(desktopButton, LV_ALIGN_TOP_MID, 0, 82);

  lv_obj_t *thirdDeviceButton = makeDeviceButton(screen, 2, 0xffd166);
  lv_obj_add_event_cb(thirdDeviceButton, onWakeClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(2));
  lv_obj_align(thirdDeviceButton, LV_ALIGN_TOP_RIGHT, -32, 82);

  ipLabel = makeLabel(screen, "Wi-Fi pending", 0x9fb7c7);
  lv_obj_align(ipLabel, LV_ALIGN_BOTTOM_LEFT, 34, -28);

  lv_obj_t *targetPanel = makePanel(screen, 742, 112, 0x22f2ff);
  lv_obj_align(targetPanel, LV_ALIGN_TOP_MID, 0, 226);

  consoleLabel = makeLabel(targetPanel, "", 0x9fb7c7);
  lv_obj_set_style_text_line_space(consoleLabel, 1, 0);
  lv_obj_align(consoleLabel, LV_ALIGN_TOP_LEFT, 0, 12);
  redrawConsole();

  lv_obj_t *refreshButton = makeButton(screen, "CHECK", 0x7c3cff);
  lv_obj_add_event_cb(refreshButton, onRefreshClicked, LV_EVENT_CLICKED, nullptr);
  lv_obj_set_size(refreshButton, 150, 46);
  lv_obj_align(refreshButton, LV_ALIGN_BOTTOM_RIGHT, -32, -50);

  lv_obj_t *timeAlwaysLabel = makeLabel(screen, "TIME ALWAYS ON", 0x9fb7c7);
  lv_obj_align(timeAlwaysLabel, LV_ALIGN_BOTTOM_MID, -22, -52);

  timeAlwaysSwitch = lv_switch_create(screen);
  lv_obj_set_size(timeAlwaysSwitch, 58, 30);
  lv_obj_align(timeAlwaysSwitch, LV_ALIGN_BOTTOM_MID, 96, -47);
  lv_obj_add_event_cb(timeAlwaysSwitch, onTimeAlwaysChanged, LV_EVENT_VALUE_CHANGED, nullptr);

  sleepOverlay = lv_obj_create(screen);
  lv_obj_set_size(sleepOverlay, 800, 480);
  lv_obj_set_style_bg_color(sleepOverlay, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(sleepOverlay, LV_OPA_COVER, 0);
  lv_obj_clear_flag(sleepOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(sleepOverlay, onSleepOverlayClicked, LV_EVENT_CLICKED, nullptr);

  sleepClockLabel = makeLabel(sleepOverlay, "--:--", 0x22f2ff);
  setFont(sleepClockLabel, &font_orbitron_136);
  lv_obj_set_style_text_align(sleepClockLabel, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(sleepClockLabel, LV_OBJ_FLAG_HIDDEN);

  lv_obj_add_flag(sleepOverlay, LV_OBJ_FLAG_HIDDEN);

  updateNetworkLabels();
  updateClockLabel();
}

void updateDeviceDots() {
  for (uint8_t i = 0; i < deviceCount; ++i) {
    setDotColor(statusDots[i], pingStates[i].online ? 0x1dff72 : 0xff3333);
  }
}

void pollNextDeviceStatus(uint32_t now) {
  if (WiFi.status() != WL_CONNECTED || now - lastStatusPollMs < statusPollMs) {
    return;
  }

  lastStatusPollMs = now;
  static char text[80];
  snprintf(text, sizeof(text), "ping %s %s", devices[nextPollDevice].name, devices[nextPollDevice].ip);
  logAction(text);
  status_check::startPing(deviceIps[nextPollDevice], &pingStates[nextPollDevice]);
  nextPollDevice = (nextPollDevice + 1) % deviceCount;
}

void runAutoConnectIfNeeded() {
  if (!autoConnectPending) {
    return;
  }

  autoConnectPending = false;
  logAction("wifi auto-connect");
  lv_refr_now(nullptr);

  const bool ok = network::connect();
  logAction(ok ? "wifi connected" : "wifi failed");
  updateNetworkLabels();
  updateClockLabel();
}

}  // namespace

void begin() {
  panel_driver::begin();
  lv_init();

  display = lv_display_create(panel_driver::width, panel_driver::height);
  lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(display, panel_driver::flush);
  lv_display_set_buffers(display, drawBuffer, nullptr, sizeof(drawBuffer), LV_DISPLAY_RENDER_MODE_PARTIAL);

  touchInput = lv_indev_create();
  lv_indev_set_type(touchInput, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touchInput, panel_driver::readTouch);

  buildScreen();
  for (uint8_t i = 0; i < deviceCount; ++i) {
    deviceIps[i].fromString(devices[i].ip);
  }
  lastTickMs = millis();
  lastInteractionMs = lastTickMs;
}

void loop() {
  const uint32_t now = millis();
  lv_tick_inc(now - lastTickMs);
  lastTickMs = now;

  if (sleeping) {
    if (timeAlwaysOn && now - lastClockUpdateMs >= clockRefreshMs) {
      lastClockUpdateMs = now;
      updateSleepClockLabel();
    }
  } else {
    runAutoConnectIfNeeded();

    if (now - lastClockUpdateMs >= clockRefreshMs) {
      lastClockUpdateMs = now;
      updateClockLabel();
    }

    if (now - lastNetworkUpdateMs >= networkRefreshMs) {
      lastNetworkUpdateMs = now;
      updateNetworkLabels();
    }

    pollNextDeviceStatus(now);
    updateDeviceDots();

    if (now - lastInteractionMs >= idleSleepMs) {
      enterSleep();
    }

  }

  lv_timer_handler();
}

void startAutoConnect() {
  autoConnectPending = true;
}

void setStatusText(const char *text) {
  logAction(text);
}

}  // namespace ui
