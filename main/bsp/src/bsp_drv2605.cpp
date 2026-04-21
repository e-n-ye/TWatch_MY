#include "bsp_drv2605.h"

#include <cstddef>

#include <esp_log.h>

#include "bsp_bus_i2c.h"

namespace {

constexpr char kLogTag[] = "bsp_drv2605";

constexpr uint8_t kDeviceAddress = 0x5AU;
constexpr uint8_t kRegStatus = 0x00U;
constexpr uint8_t kRegMode = 0x01U;
constexpr uint8_t kRegRtPlaybackInput = 0x02U;
constexpr uint8_t kRegLibrarySelection = 0x03U;
constexpr uint8_t kRegWaveformSeq1 = 0x04U;
constexpr uint8_t kRegGo = 0x0CU;
constexpr uint8_t kRegOverdriveTimeOffset = 0x0DU;
constexpr uint8_t kRegSustainTimeOffsetPositive = 0x0EU;
constexpr uint8_t kRegSustainTimeOffsetNegative = 0x0FU;
constexpr uint8_t kRegBrakeTimeOffset = 0x10U;
constexpr uint8_t kRegAudioMaxInput = 0x14U;
constexpr uint8_t kRegFeedbackControl = 0x1AU;
constexpr uint8_t kRegControl3 = 0x1DU;

constexpr uint8_t kStatusDeviceIdShift = 5U;
constexpr uint8_t kFeedbackLraBit = 0x80U;
constexpr uint8_t kControl3ErmOpenLoopBit = 0x20U;
constexpr uint8_t kModeInternalTrigger = 0x00U;
constexpr uint8_t kLibraryTs2200A = 0x01U;
constexpr uint8_t kDefaultEffectId = 0x01U;
constexpr uint8_t kStopEffectId = 0x00U;
constexpr uint8_t kAudioMaxInputDefault = 0x64U;
constexpr uint8_t kDeviceIdDrv2605 = 3U;
constexpr uint8_t kDeviceIdDrv2605l = 7U;
constexpr uint32_t kTimeoutMs = 100;

bool g_ready = false;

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

bool write_registers(uint8_t start_reg, const uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  uint8_t payload[10] = {};
  if ((size + 1U) > sizeof(payload)) {
    return false;
  }

  payload[0] = start_reg;
  for (size_t i = 0; i < size; ++i) {
    payload[i + 1U] = data[i];
  }

  const twatch::bsp::I2cRequest request {
      .device_address = kDeviceAddress,
      .operation = twatch::bsp::I2cOperation::Write,
      .tx_data = payload,
      .tx_size = size + 1U,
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

bool is_supported_device_id(uint8_t device_id) {
  return device_id == kDeviceIdDrv2605 || device_id == kDeviceIdDrv2605l;
}

}  // namespace

namespace twatch::bsp {

Drv2605InitStatus drv2605_init() {
  if (g_ready) {
    return Drv2605InitStatus::Ok;
  }

  uint8_t status = 0;
  if (!read_register(kRegStatus, &status)) {
    ESP_LOGE(kLogTag, "failed to probe drv2605");
    return Drv2605InitStatus::TransportError;
  }

  const uint8_t device_id = static_cast<uint8_t>((status >> kStatusDeviceIdShift) & 0x07U);
  if (!is_supported_device_id(device_id)) {
    ESP_LOGE(kLogTag, "unexpected drv2605 device id: raw=0x%02x id=%u", status, device_id);
    return Drv2605InitStatus::NotFound;
  }

  const uint8_t init_waveform[] = {kDefaultEffectId, kStopEffectId};
  // Configure the actuator as ERM, not LRA:
  // - Feedback Control (0x1A) bit 7 = 0 selects ERM mode
  // - Control3 (0x1D) ERM_OPEN_LOOP = 1 keeps the ROM library in ERM open-loop mode
  // This matches the current TTGO reference bring-up and the ERM-oriented internal library choice.
  if (!write_register(kRegMode, kModeInternalTrigger) ||
      !write_register(kRegRtPlaybackInput, 0x00U) ||
      !write_register(kRegLibrarySelection, kLibraryTs2200A) ||
      !write_registers(kRegWaveformSeq1, init_waveform, sizeof(init_waveform)) ||
      !write_register(kRegOverdriveTimeOffset, 0x00U) ||
      !write_register(kRegSustainTimeOffsetPositive, 0x00U) ||
      !write_register(kRegSustainTimeOffsetNegative, 0x00U) ||
      !write_register(kRegBrakeTimeOffset, 0x00U) ||
      !write_register(kRegAudioMaxInput, kAudioMaxInputDefault) ||
      !update_register_bits(kRegFeedbackControl, kFeedbackLraBit, 0x00U) ||
      !update_register_bits(kRegControl3, 0x00U, kControl3ErmOpenLoopBit)) {
    ESP_LOGE(kLogTag, "failed to configure drv2605 registers");
    return Drv2605InitStatus::TransportError;
  }

  g_ready = true;
  ESP_LOGI(kLogTag,
           "drv2605 ready: status=0x%02x device_id=%u library=%u mode=inttrig actuator=ERM open_loop=1",
           status,
           static_cast<unsigned>(device_id),
           static_cast<unsigned>(kLibraryTs2200A));
  return Drv2605InitStatus::Ok;
}

bool drv2605_is_ready() {
  return g_ready;
}

bool drv2605_play_effect(uint8_t effect_id) {
  if (!g_ready || effect_id == kStopEffectId) {
    return false;
  }

  const uint8_t sequence[] = {
      static_cast<uint8_t>(effect_id & 0x7FU),
      kStopEffectId,
  };
  if (!write_registers(kRegWaveformSeq1, sequence, sizeof(sequence)) ||
      !write_register(kRegGo, 0x01U)) {
    ESP_LOGW(kLogTag, "failed to start effect: id=%u", static_cast<unsigned>(effect_id));
    return false;
  }

  ESP_LOGI(kLogTag, "play effect: id=%u", static_cast<unsigned>(effect_id));
  return true;
}

}  // namespace twatch::bsp
