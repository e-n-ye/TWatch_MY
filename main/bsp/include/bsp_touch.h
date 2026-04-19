#pragma once

#include <cstdint>

namespace twatch::bsp {

struct TouchSample {
  bool pressed;
  uint16_t x;
  uint16_t y;
  uint8_t points;
};

bool touch_init();
bool touch_is_ready();
bool touch_irq_is_asserted();
bool touch_read_sample(TouchSample* sample);

}  // namespace twatch::bsp
