#pragma once

#include <cstdint>

namespace twatch::bsp {

enum class PmuInitStatus : uint8_t {
  Ok,
  NotReady,
  NotFound,
  TransportError,
};

enum class PmuChargeState : uint8_t {
  Trickle = 0,
  PreCharge = 1,
  ConstantCurrent = 2,
  ConstantVoltage = 3,
  ChargeDone = 4,
  Stop = 5,
  Unknown = 6,
  Discharging = 7,
};

struct PmuPowerStatus {
  uint16_t raw_status;
  bool battery_present;
  bool battery_active;
  bool vbus_good;
  bool vbus_present;
  bool charging;
  bool discharge_active;
  bool power_on;
  bool charge_done;
  bool battery_voltage_valid;
  uint16_t battery_mv;
  uint16_t vbus_mv;
  int16_t battery_percent;
  PmuChargeState charge_state;
};

struct PmuIrqStatus {
  uint32_t raw;
  bool button_pressed;
  bool button_released;
  bool button_short_press;
  bool button_long_press;
  bool battery_inserted;
  bool battery_removed;
  bool vbus_inserted;
  bool vbus_removed;
  bool charge_started;
  bool charge_done;
};

struct PmuDebugSnapshot {
  uint8_t status1;
  uint8_t status2;
  uint8_t adc_channel_ctrl;
  uint8_t battery_detect_ctrl;
  uint8_t irq_enable1;
  uint8_t irq_enable2;
  uint8_t irq_enable3;
  uint8_t battery_percent_raw;
};

PmuInitStatus pmu_init();
bool pmu_read_power_status(PmuPowerStatus* status);
bool pmu_read_irq_status(PmuIrqStatus* status);
bool pmu_read_debug_snapshot(PmuDebugSnapshot* snapshot);
bool pmu_clear_irq_status();
bool pmu_set_drv2605_power_enabled(bool enabled);
bool pmu_shutdown();

}  // namespace twatch::bsp
