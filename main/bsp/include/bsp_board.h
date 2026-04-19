#pragma once

#include <stdbool.h>

namespace twatch::bsp {

struct BoardConfig {
  const char* name;
  unsigned int tft_width;
  unsigned int tft_height;
  int tft_miso;
  int tft_mosi;
  int tft_sclk;
  int tft_cs;
  int tft_dc;
  int tft_reset;
  int tft_backlight;
  int touch_sda;
  int touch_scl;
  int touch_int;
  unsigned int i2c_port;
  int i2c_sda;
  int i2c_scl;
  unsigned int i2c_clock_hz;
  int rtc_int;
  int pmu_int;
  int bma423_int;
};

const BoardConfig& board_config();
void board_init();
void board_backlight_set(bool enabled);
bool board_backlight_is_enabled();

}  // namespace twatch::bsp
