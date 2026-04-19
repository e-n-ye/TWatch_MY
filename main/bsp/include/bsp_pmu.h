#pragma once

#include <cstdint>

namespace twatch::bsp {

enum class PmuInitStatus : uint8_t {
  Ok,
  NotReady,
  NotFound,
  TransportError,
};

struct PmuIrqStatus {
  uint32_t raw;
  bool button_pressed;
  bool button_released;
  bool button_short_press;
  bool button_long_press;
};

PmuInitStatus pmu_init();
bool pmu_read_irq_status(PmuIrqStatus* status);
bool pmu_clear_irq_status();

}  // namespace twatch::bsp
