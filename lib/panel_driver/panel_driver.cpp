#include "panel_driver.h"

#include <LovyanGFX.hpp>
#include <TAMC_GT911.h>
#include <Wire.h>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>

namespace panel_driver {
namespace {

constexpr int backlightPin = 2;
constexpr int backlightPwmChannel = 0;
constexpr int backlightPwmFrequency = 5000;
constexpr int backlightPwmResolution = 8;
constexpr int touchSda = 19;
constexpr int touchScl = 20;

class CrowPanelDisplay : public lgfx::LGFX_Device {
 public:
  CrowPanelDisplay() {
    {
      auto cfg = bus_.config();
      cfg.panel = &panel_;

      cfg.pin_d0 = GPIO_NUM_8;
      cfg.pin_d1 = GPIO_NUM_3;
      cfg.pin_d2 = GPIO_NUM_46;
      cfg.pin_d3 = GPIO_NUM_9;
      cfg.pin_d4 = GPIO_NUM_1;
      cfg.pin_d5 = GPIO_NUM_5;
      cfg.pin_d6 = GPIO_NUM_6;
      cfg.pin_d7 = GPIO_NUM_7;
      cfg.pin_d8 = GPIO_NUM_15;
      cfg.pin_d9 = GPIO_NUM_16;
      cfg.pin_d10 = GPIO_NUM_4;
      cfg.pin_d11 = GPIO_NUM_45;
      cfg.pin_d12 = GPIO_NUM_48;
      cfg.pin_d13 = GPIO_NUM_47;
      cfg.pin_d14 = GPIO_NUM_21;
      cfg.pin_d15 = GPIO_NUM_14;

      cfg.pin_henable = GPIO_NUM_40;
      cfg.pin_vsync = GPIO_NUM_41;
      cfg.pin_hsync = GPIO_NUM_39;
      cfg.pin_pclk = GPIO_NUM_0;
      cfg.freq_write = 15000000;

      cfg.hsync_polarity = 0;
      cfg.hsync_front_porch = 8;
      cfg.hsync_pulse_width = 4;
      cfg.hsync_back_porch = 43;
      cfg.vsync_polarity = 0;
      cfg.vsync_front_porch = 8;
      cfg.vsync_pulse_width = 4;
      cfg.vsync_back_porch = 12;

      cfg.pclk_active_neg = 1;
      cfg.de_idle_high = 0;
      cfg.pclk_idle_high = 0;

      bus_.config(cfg);
    }

    {
      auto cfg = panel_.config();
      cfg.memory_width = panel_driver::width;
      cfg.memory_height = panel_driver::height;
      cfg.panel_width = panel_driver::width;
      cfg.panel_height = panel_driver::height;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      panel_.config(cfg);
    }

    panel_.setBus(&bus_);
    setPanel(&panel_);
  }

 private:
  lgfx::Bus_RGB bus_;
  lgfx::Panel_RGB panel_;
};

CrowPanelDisplay display;
TAMC_GT911 touch(touchSda, touchScl, -1, -1, width, height);

}  // namespace

void begin() {
  Wire.begin(touchSda, touchScl);
  touch.begin();
  touch.setRotation(ROTATION_NORMAL);

  display.begin();
  display.fillScreen(TFT_BLACK);

  ledcSetup(backlightPwmChannel, backlightPwmFrequency, backlightPwmResolution);
  ledcAttachPin(backlightPin, backlightPwmChannel);
  setBacklightBrightness(255);
}

void flush(lv_display_t *lvDisplay, const lv_area_t *area, uint8_t *pxMap) {
  const int32_t w = area->x2 - area->x1 + 1;
  const int32_t h = area->y2 - area->y1 + 1;

  display.pushImageDMA(area->x1, area->y1, w, h, reinterpret_cast<lgfx::rgb565_t *>(pxMap));
  lv_display_flush_ready(lvDisplay);
}

void readTouch(lv_indev_t *, lv_indev_data_t *data) {
  touch.read();

  if (!touch.isTouched) {
    data->state = LV_INDEV_STATE_RELEASED;
    return;
  }

  data->state = LV_INDEV_STATE_PRESSED;
  data->point.x = map(touch.points[0].x, width, 0, 0, width - 1);
  data->point.y = map(touch.points[0].y, height, 0, 0, height - 1);
}

bool touched() {
  touch.read();
  return touch.isTouched;
}

void setBacklight(bool enabled) {
  setBacklightBrightness(enabled ? 255 : 0);
}

void setBacklightBrightness(uint8_t brightness) {
  ledcWrite(backlightPwmChannel, brightness);
}

}  // namespace panel_driver
