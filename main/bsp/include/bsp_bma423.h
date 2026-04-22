#pragma once

#include <cstdint>

namespace twatch::bsp {

enum class Bma423InitStatus : uint8_t {
  Ok,
  NotReady,
  NotFound,
  TransportError,
};

struct Bma423IrqStatus {
  uint16_t raw;
  uint8_t status_raw;
  bool step_counter;
  bool accel_data_ready;
  bool status_data_ready;
  bool any_motion;
  bool tilt;
  bool double_tap;
  bool error;
};

struct Bma423AccelSample {
  int16_t x_mg;
  int16_t y_mg;
  int16_t z_mg;
};

struct Bma423AnyMotionConfig {
  uint16_t duration;
  uint16_t threshold;
  uint8_t axes_en;
};

Bma423InitStatus bma423_init();
bool bma423_is_ready();
bool bma423_set_any_motion_config(const Bma423AnyMotionConfig* config);
bool bma423_set_accel_data_ready_interrupt_enabled(bool enabled);
bool bma423_set_any_motion_interrupt_enabled(bool enabled);
bool bma423_set_double_tap_interrupt_enabled(bool enabled);
bool bma423_set_step_counter_interrupt_enabled(bool enabled);
bool bma423_read_irq_status(Bma423IrqStatus* status);
bool bma423_read_accel(Bma423AccelSample* sample);
bool bma423_read_step_count(uint32_t* step_count);

}  // namespace twatch::bsp
