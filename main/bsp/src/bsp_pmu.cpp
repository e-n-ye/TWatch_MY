#include "bsp_pmu.h"

#include <cstddef>

#include <esp_log.h>

#include "bsp_bus_i2c.h"

namespace {

constexpr char kLogTag[] = "bsp_pmu";

constexpr uint8_t kDeviceAddress = 0x34;
constexpr uint8_t kRegStatus1 = 0x00;
constexpr uint8_t kRegStatus2 = 0x01;
constexpr uint8_t kRegChipId = 0x03;
constexpr uint8_t kRegCommonConfig = 0x10;
constexpr uint8_t kRegPowerOffEnable = 0x22;
constexpr uint8_t kRegAdcChannelCtrl = 0x30;
constexpr uint8_t kRegIrqEnable1 = 0x40;
constexpr uint8_t kRegIrqEnable2 = 0x41;
constexpr uint8_t kRegIrqEnable3 = 0x42;
constexpr uint8_t kRegIrqStatus1 = 0x48;
constexpr uint8_t kRegIrqStatus2 = 0x49;
constexpr uint8_t kRegIrqStatus3 = 0x4A;
constexpr uint8_t kRegBatteryDetectCtrl = 0x68;
constexpr uint8_t kRegLdoOnOffControl0 = 0x90;
constexpr uint8_t kRegBldo2Voltage = 0x97;
constexpr uint8_t kRegBatteryPercent = 0xA4;
constexpr uint8_t kRegBatteryVoltageHigh = 0x34;
constexpr uint8_t kRegBatteryVoltageLow = 0x35;
constexpr uint8_t kRegVbusVoltageHigh = 0x38;
constexpr uint8_t kRegVbusVoltageLow = 0x39;

constexpr uint8_t kChipIdAxp2101 = 0x4A;

constexpr uint8_t kMaskStatus1VbusGood = 1U << 5;
constexpr uint8_t kMaskStatus1BatteryPresent = 1U << 3;
constexpr uint8_t kMaskStatus1BatteryActive = 1U << 2;
constexpr uint8_t kMaskStatus2ChargeState = 0x07U;
constexpr uint8_t kMaskStatus2PowerMode = 0xE0U;
constexpr uint8_t kMaskStatus2VbusAbsent = 1U << 3;
constexpr uint8_t kMaskStatus2PowerOn = 1U << 4;
constexpr uint8_t kPowerModeCharging = 0x01U;
constexpr uint8_t kPowerModeDischarging = 0x02U;
constexpr uint8_t kChargeStateDone = 0x04U;

constexpr uint8_t kMaskAdcBatteryVoltage = 1U << 0;
constexpr uint8_t kMaskAdcTsPin = 1U << 1;
constexpr uint8_t kMaskAdcVbusVoltage = 1U << 2;
constexpr uint8_t kMaskAdcSystemVoltage = 1U << 3;
constexpr uint8_t kMaskBatteryDetectEnable = 1U << 0;
constexpr uint8_t kMaskBldo2Enable = 1U << 5;

constexpr uint8_t kIrqMaskButtonReleased = 1U << 0;
constexpr uint8_t kIrqMaskButtonPressed = 1U << 1;
constexpr uint8_t kIrqMaskButtonLongPress = 1U << 2;
constexpr uint8_t kIrqMaskButtonShortPress = 1U << 3;
constexpr uint8_t kIrqMaskBatteryRemoved = 1U << 4;
constexpr uint8_t kIrqMaskBatteryInserted = 1U << 5;
constexpr uint8_t kIrqMaskVbusRemoved = 1U << 6;
constexpr uint8_t kIrqMaskVbusInserted = 1U << 7;
constexpr uint8_t kIrqMaskEnable2 = kIrqMaskButtonReleased |
                                    kIrqMaskButtonPressed |
                                    kIrqMaskButtonLongPress |
                                    kIrqMaskButtonShortPress |
                                    kIrqMaskBatteryRemoved |
                                    kIrqMaskBatteryInserted |
                                    kIrqMaskVbusRemoved |
                                    kIrqMaskVbusInserted;
constexpr uint8_t kIrqMaskEnable3 = 0x00U;
constexpr uint8_t kBldo2Voltage3300MvCode = 0x1CU;

constexpr uint32_t kTimeoutMs = 100;

bool read_register(uint8_t reg, uint8_t* value) {
  if (value == nullptr) {
    return false;
  }

  const twatch::bsp::I2cRequest request {
      .device_address = kDeviceAddress,
      .operation = twatch::bsp::I2cOperation::WriteRead,
      .tx_data = &reg,
      .tx_size = 1,
      .rx_data = value,
      .rx_size = 1,
      .timeout_ms = kTimeoutMs,
  };
  return twatch::bsp::bus_i2c_submit(request) == twatch::bsp::I2cStatus::Ok;
}

bool read_registers(uint8_t start_reg, uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  const twatch::bsp::I2cRequest request {
      .device_address = kDeviceAddress,
      .operation = twatch::bsp::I2cOperation::WriteRead,
      .tx_data = &start_reg,
      .tx_size = 1,
      .rx_data = data,
      .rx_size = size,
      .timeout_ms = kTimeoutMs,
  };
  return twatch::bsp::bus_i2c_submit(request) == twatch::bsp::I2cStatus::Ok;
}

bool write_register(uint8_t reg, uint8_t value) {
  const uint8_t payload[] = {reg, value};
  const twatch::bsp::I2cRequest request {
      .device_address = kDeviceAddress,
      .operation = twatch::bsp::I2cOperation::Write,
      .tx_data = payload,
      .tx_size = sizeof(payload),
      .rx_data = nullptr,
      .rx_size = 0,
      .timeout_ms = kTimeoutMs,
  };
  return twatch::bsp::bus_i2c_submit(request) == twatch::bsp::I2cStatus::Ok;
}

bool update_register_bits(uint8_t reg, uint8_t clear_mask, uint8_t set_mask) {
  uint8_t value = 0;
  if (!read_register(reg, &value)) {
    return false;
  }

  value = static_cast<uint8_t>((value & ~clear_mask) | set_mask);
  return write_register(reg, value);
}

uint16_t decode_h6_l8(uint8_t high, uint8_t low) {
  return static_cast<uint16_t>(((high & 0x3FU) << 8) | low);
}

uint16_t decode_h5_l8(uint8_t high, uint8_t low) {
  return static_cast<uint16_t>(((high & 0x1FU) << 8) | low);
}

bool read_battery_voltage_mv(uint16_t* value_mv) {
  if (value_mv == nullptr) {
    return false;
  }

  uint8_t raw[2] = {};
  if (!read_registers(kRegBatteryVoltageHigh, raw, sizeof(raw))) {
    return false;
  }

  *value_mv = decode_h5_l8(raw[0], raw[1]);
  return true;
}

bool read_vbus_voltage_mv(uint16_t* value_mv) {
  if (value_mv == nullptr) {
    return false;
  }

  uint8_t raw[2] = {};
  if (!read_registers(kRegVbusVoltageHigh, raw, sizeof(raw))) {
    return false;
  }

  *value_mv = decode_h6_l8(raw[0], raw[1]);
  return true;
}

bool configure_status_measurements() {
  // Match TTGO bring-up: disable TS pin measurement on boards without battery temperature wiring,
  // otherwise AXP2101 charging state can become abnormal under USB power.
  if (!update_register_bits(kRegAdcChannelCtrl,
                            kMaskAdcTsPin,
                            kMaskAdcBatteryVoltage | kMaskAdcVbusVoltage | kMaskAdcSystemVoltage)) {
    return false;
  }

  return update_register_bits(kRegBatteryDetectCtrl, 0, kMaskBatteryDetectEnable);
}

bool configure_interrupt_masks() {
  return write_register(kRegIrqEnable1, 0x00U) &&
         write_register(kRegIrqEnable2, kIrqMaskEnable2) &&
         write_register(kRegIrqEnable3, kIrqMaskEnable3);
}

}  // namespace

namespace twatch::bsp {

bool pmu_read_power_status(PmuPowerStatus* status) {
  if (status == nullptr) {
    return false;
  }

  uint8_t status_regs[2] = {};
  if (!read_registers(kRegStatus1, status_regs, sizeof(status_regs))) {
    ESP_LOGE(kLogTag, "failed to read pmu status registers");
    return false;
  }

  uint8_t battery_percent = 0;
  if (!read_register(kRegBatteryPercent, &battery_percent)) {
    ESP_LOGW(kLogTag, "failed to read pmu battery percentage");
    battery_percent = 0xFFU;
  }

  const uint8_t status1 = status_regs[0];
  const uint8_t status2 = status_regs[1];
  const auto charge_state_raw =
      static_cast<PmuChargeState>(status2 & kMaskStatus2ChargeState);
  const uint8_t power_mode = static_cast<uint8_t>((status2 & kMaskStatus2PowerMode) >> 5);

  status->raw_status = static_cast<uint16_t>(((status1 & 0x1FU) << 8) | (status2 & 0x1FU));
  status->battery_present = (status1 & kMaskStatus1BatteryPresent) != 0U;
  status->battery_active = (status1 & kMaskStatus1BatteryActive) != 0U;
  status->vbus_good = (status1 & kMaskStatus1VbusGood) != 0U;
  status->vbus_present = (status2 & kMaskStatus2VbusAbsent) == 0U && status->vbus_good;
  status->charging = power_mode == kPowerModeCharging;
  status->discharge_active = power_mode == kPowerModeDischarging;
  status->power_on = (status2 & kMaskStatus2PowerOn) != 0U;
  status->charge_done = (status2 & kMaskStatus2ChargeState) == kChargeStateDone;
  status->battery_voltage_valid = false;
  status->battery_mv = 0;
  status->vbus_mv = 0;
  status->battery_percent =
      status->battery_present && battery_percent <= 100U ? static_cast<int16_t>(battery_percent) : -1;
  status->charge_state = charge_state_raw;

  if (!read_battery_voltage_mv(&status->battery_mv)) {
    ESP_LOGW(kLogTag, "failed to read pmu battery voltage");
  } else {
    status->battery_voltage_valid = true;
  }

  if (status->vbus_present && !read_vbus_voltage_mv(&status->vbus_mv)) {
    ESP_LOGW(kLogTag, "failed to read pmu vbus voltage");
  }

  return true;
}

bool pmu_read_debug_snapshot(PmuDebugSnapshot* snapshot) {
  if (snapshot == nullptr) {
    return false;
  }

  uint8_t status_regs[2] = {};
  if (!read_registers(kRegStatus1, status_regs, sizeof(status_regs))) {
    return false;
  }

  if (!read_register(kRegAdcChannelCtrl, &snapshot->adc_channel_ctrl) ||
      !read_register(kRegBatteryDetectCtrl, &snapshot->battery_detect_ctrl) ||
      !read_register(kRegIrqEnable1, &snapshot->irq_enable1) ||
      !read_register(kRegIrqEnable2, &snapshot->irq_enable2) ||
      !read_register(kRegIrqEnable3, &snapshot->irq_enable3) ||
      !read_register(kRegBatteryPercent, &snapshot->battery_percent_raw)) {
    return false;
  }

  snapshot->status1 = status_regs[0];
  snapshot->status2 = status_regs[1];
  return true;
}

PmuInitStatus pmu_init() {
  uint8_t chip_id = 0;
  if (!read_register(kRegChipId, &chip_id)) {
    ESP_LOGE(kLogTag, "failed to read chip id from pmu");
    return PmuInitStatus::TransportError;
  }

  if (chip_id != kChipIdAxp2101) {
    ESP_LOGE(kLogTag, "unexpected pmu chip id: 0x%02x", chip_id);
    return PmuInitStatus::NotFound;
  }

  if (!pmu_clear_irq_status()) {
    ESP_LOGW(kLogTag, "failed to clear stale pmu irq status before enabling button events");
  }

  uint8_t power_off_enable = 0;
  if (!read_register(kRegPowerOffEnable, &power_off_enable)) {
    ESP_LOGE(kLogTag, "failed to read pmu power-off control register");
    return PmuInitStatus::TransportError;
  }

  // Clear long-press shutdown so PEK IRQs can be observed without the PMU powering off the board.
  const uint8_t new_power_off_enable = static_cast<uint8_t>(power_off_enable & ~0x02U);
  if (!write_register(kRegPowerOffEnable, new_power_off_enable)) {
    ESP_LOGE(kLogTag, "failed to disable pmu long-press shutdown");
    return PmuInitStatus::TransportError;
  }

  if (!configure_status_measurements()) {
    ESP_LOGE(kLogTag, "failed to enable pmu detection or measurement paths");
    return PmuInitStatus::TransportError;
  }

  if (!configure_interrupt_masks()) {
    ESP_LOGE(kLogTag, "failed to program pmu irq enable registers");
    return PmuInitStatus::TransportError;
  }

  if (!pmu_clear_irq_status()) {
    ESP_LOGW(kLogTag, "failed to clear pmu irq status after enabling button events");
  }

  uint8_t irq_enable1 = 0;
  uint8_t irq_enable2 = 0;
  uint8_t irq_enable3 = 0;
  if (!read_register(kRegIrqEnable1, &irq_enable1) ||
      !read_register(kRegIrqEnable2, &irq_enable2) ||
      !read_register(kRegIrqEnable3, &irq_enable3)) {
    ESP_LOGE(kLogTag, "failed to verify pmu irq enable registers");
    return PmuInitStatus::TransportError;
  }

  ESP_LOGI(kLogTag,
           "axp2101 ready: chip=0x%02x irq_en=[0x%02x 0x%02x 0x%02x] pwroff=0x%02x",
           chip_id,
           irq_enable1,
           irq_enable2,
           irq_enable3,
           new_power_off_enable);
  return PmuInitStatus::Ok;
}

bool pmu_read_irq_status(PmuIrqStatus* status) {
  if (status == nullptr) {
    return false;
  }

  uint8_t raw[3] = {};
  if (!read_registers(kRegIrqStatus1, raw, sizeof(raw))) {
    ESP_LOGE(kLogTag, "failed to read pmu irq status");
    return false;
  }

  const uint32_t combined = (static_cast<uint32_t>(raw[0]) << 16) |
                            (static_cast<uint32_t>(raw[1]) << 8) |
                            static_cast<uint32_t>(raw[2]);

  status->raw = combined;
  status->button_pressed = (raw[1] & kIrqMaskButtonPressed) != 0U;
  status->button_released = (raw[1] & kIrqMaskButtonReleased) != 0U;
  status->button_short_press = (raw[1] & kIrqMaskButtonShortPress) != 0U;
  status->button_long_press = (raw[1] & kIrqMaskButtonLongPress) != 0U;
  status->battery_removed = (raw[1] & kIrqMaskBatteryRemoved) != 0U;
  status->battery_inserted = (raw[1] & kIrqMaskBatteryInserted) != 0U;
  status->vbus_removed = (raw[1] & kIrqMaskVbusRemoved) != 0U;
  status->vbus_inserted = (raw[1] & kIrqMaskVbusInserted) != 0U;
  status->charge_started = false;
  status->charge_done = false;
  return true;
}

bool pmu_clear_irq_status() {
  return write_register(kRegIrqStatus1, 0xFFU) &&
         write_register(kRegIrqStatus2, 0xFFU) &&
         write_register(kRegIrqStatus3, 0xFFU);
}

bool pmu_set_drv2605_power_enabled(bool enabled) {
  if (enabled && !write_register(kRegBldo2Voltage, kBldo2Voltage3300MvCode)) {
    ESP_LOGE(kLogTag, "failed to configure drv2605 rail voltage");
    return false;
  }

  if (!update_register_bits(kRegLdoOnOffControl0,
                            kMaskBldo2Enable,
                            enabled ? kMaskBldo2Enable : 0U)) {
    ESP_LOGE(kLogTag, "failed to %s drv2605 rail", enabled ? "enable" : "disable");
    return false;
  }

  ESP_LOGI(kLogTag, "drv2605 rail %s: bldo2=3300mV", enabled ? "enabled" : "disabled");
  return true;
}

bool pmu_shutdown() {
  if (!update_register_bits(kRegCommonConfig, 0, 0x01U)) {
    ESP_LOGE(kLogTag, "failed to request pmu shutdown");
    return false;
  }
  ESP_LOGI(kLogTag, "pmu shutdown requested");
  return true;
}

}  // namespace twatch::bsp
