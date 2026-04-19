#include "bsp_pmu.h"

#include <cstddef>

#include <esp_log.h>

#include "bsp_bus_i2c.h"

namespace {

constexpr char kLogTag[] = "bsp_pmu";

constexpr uint8_t kDeviceAddress = 0x34;
constexpr uint8_t kRegChipId = 0x03;
constexpr uint8_t kRegPowerOffEnable = 0x22;
constexpr uint8_t kRegIrqEnable1 = 0x40;
constexpr uint8_t kRegIrqEnable2 = 0x41;
constexpr uint8_t kRegIrqEnable3 = 0x42;
constexpr uint8_t kRegIrqStatus1 = 0x48;
constexpr uint8_t kRegIrqStatus2 = 0x49;
constexpr uint8_t kRegIrqStatus3 = 0x4A;

constexpr uint8_t kChipIdAxp2101 = 0x4A;

constexpr uint8_t kIrqMaskButtonReleased = 1U << 0;    // PKEY positive edge
constexpr uint8_t kIrqMaskButtonPressed = 1U << 1;     // PKEY negative edge
constexpr uint8_t kIrqMaskButtonLongPress = 1U << 2;
constexpr uint8_t kIrqMaskButtonShortPress = 1U << 3;
constexpr uint8_t kIrqMaskButtonEvents = kIrqMaskButtonReleased |
                                         kIrqMaskButtonPressed |
                                         kIrqMaskButtonLongPress |
                                         kIrqMaskButtonShortPress;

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

}  // namespace

namespace twatch::bsp {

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

  // Own the PMU interrupt mask explicitly: only button edge/press events stay enabled.
  if (!write_register(kRegIrqEnable1, 0x00U) ||
      !write_register(kRegIrqEnable2, kIrqMaskButtonEvents) ||
      !write_register(kRegIrqEnable3, 0x00U)) {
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
  return true;
}

bool pmu_clear_irq_status() {
  return write_register(kRegIrqStatus1, 0xFFU) &&
         write_register(kRegIrqStatus2, 0xFFU) &&
         write_register(kRegIrqStatus3, 0xFFU);
}

}  // namespace twatch::bsp
