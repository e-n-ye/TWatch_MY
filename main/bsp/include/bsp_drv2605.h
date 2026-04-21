#pragma once

#include <cstdint>

namespace twatch::bsp {

enum class Drv2605InitStatus : uint8_t {
  Ok,
  NotReady,
  NotFound,
  TransportError,
};

Drv2605InitStatus drv2605_init();
bool drv2605_is_ready();
bool drv2605_play_effect(uint8_t effect_id);

}  // namespace twatch::bsp
