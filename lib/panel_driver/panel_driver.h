#pragma once

#include <Arduino.h>
#include <lvgl.h>

namespace panel_driver {

constexpr int width = 800;
constexpr int height = 480;

void begin();
void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pxMap);
void readTouch(lv_indev_t *indev, lv_indev_data_t *data);
bool touched();
void setBacklight(bool enabled);
void setBacklightBrightness(uint8_t brightness);

}  // namespace panel_driver
