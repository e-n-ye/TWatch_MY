#include "bsp_rtc.h"

#include <cstddef>

#include <esp_log.h>

#include "bsp_board.h"
#include "bsp_bus_i2c.h"

namespace {

constexpr char kLogTag[] = "bsp_rtc";

constexpr uint8_t kDeviceAddress = 0x51;
constexpr uint8_t kRegControlStatus1 = 0x00;
constexpr uint8_t kRegSeconds = 0x02;
constexpr uint8_t kRegClkoutControl = 0x0D;

constexpr uint8_t kMaskVoltageLow = 0x80U;
constexpr uint8_t kMaskSeconds = 0x7FU;
constexpr uint8_t kMaskMinutes = 0x7FU;
constexpr uint8_t kMaskHours = 0x3FU;
constexpr uint8_t kMaskDay = 0x3FU;
constexpr uint8_t kMaskWeekday = 0x07U;
constexpr uint8_t kMaskMonth = 0x1FU;
constexpr uint8_t kMaskCentury = 0x80U;
constexpr uint8_t kClkoutDisabled = 0x00U;

constexpr uint32_t kTimeoutMs = 100;

bool g_ready = false;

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

bool write_registers(uint8_t start_reg, const uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  uint8_t payload[8] = {};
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

bool decode_bcd(uint8_t raw, uint8_t mask, uint8_t* value) {
  if (value == nullptr) {
    return false;
  }

  const uint8_t encoded = raw & mask;
  const uint8_t tens = static_cast<uint8_t>((encoded >> 4) & 0x0FU);
  const uint8_t ones = static_cast<uint8_t>(encoded & 0x0FU);
  if (tens > 9U || ones > 9U) {
    return false;
  }

  *value = static_cast<uint8_t>(tens * 10U + ones);
  return true;
}

uint8_t encode_bcd(uint8_t value) {
  return static_cast<uint8_t>(((value / 10U) << 4) | (value % 10U));
}

}  // namespace

namespace twatch::bsp {

RtcInitStatus rtc_init() {
  if (g_ready) {
    return RtcInitStatus::Ok;
  }

  uint8_t control_regs[2] = {};
  if (!read_registers(kRegControlStatus1, control_regs, sizeof(control_regs))) {
    ESP_LOGE(kLogTag, "failed to probe pcf8563");
    return RtcInitStatus::TransportError;
  }

  if (!write_register(kRegClkoutControl, kClkoutDisabled)) {
    ESP_LOGE(kLogTag, "failed to disable rtc clock output");
    return RtcInitStatus::TransportError;
  }

  g_ready = true;
  ESP_LOGI(kLogTag,
           "pcf8563 ready: ctrl=[0x%02x 0x%02x] clkout=disabled irq=%d",
           control_regs[0],
           control_regs[1],
           board_config().rtc_int);
  return RtcInitStatus::Ok;
}

bool rtc_is_ready() {
  return g_ready;
}

bool rtc_read_time(RtcDateTime* date_time) {
  if (!g_ready || date_time == nullptr) {
    return false;
  }

  uint8_t raw[7] = {};
  if (!read_registers(kRegSeconds, raw, sizeof(raw))) {
    ESP_LOGW(kLogTag, "failed to read rtc datetime registers");
    return false;
  }

  uint8_t second = 0;
  uint8_t minute = 0;
  uint8_t hour = 0;
  uint8_t day = 0;
  uint8_t weekday = 0;
  uint8_t month = 0;
  uint8_t year = 0;
  if (!decode_bcd(raw[0], kMaskSeconds, &second) ||
      !decode_bcd(raw[1], kMaskMinutes, &minute) ||
      !decode_bcd(raw[2], kMaskHours, &hour) ||
      !decode_bcd(raw[3], kMaskDay, &day) ||
      !decode_bcd(raw[4], kMaskWeekday, &weekday) ||
      !decode_bcd(raw[5], kMaskMonth, &month) ||
      !decode_bcd(raw[6], 0xFFU, &year)) {
    ESP_LOGW(kLogTag, "invalid bcd data from rtc");
    return false;
  }

  const bool century_flag = (raw[5] & kMaskCentury) != 0U;
  date_time->clock_integrity_valid = (raw[0] & kMaskVoltageLow) == 0U;
  date_time->year = static_cast<uint16_t>((century_flag ? 1900U : 2000U) + year);
  date_time->month = month;
  date_time->day = day;
  date_time->weekday = weekday;
  date_time->hour = hour;
  date_time->minute = minute;
  date_time->second = second;
  return true;
}

bool rtc_write_time(const RtcDateTime& date_time) {
  if (!g_ready) {
    return false;
  }

  if (date_time.month == 0U || date_time.month > 12U ||
      date_time.day == 0U || date_time.day > 31U ||
      date_time.weekday > 6U || date_time.hour > 23U ||
      date_time.minute > 59U || date_time.second > 59U ||
      date_time.year < 1900U || date_time.year > 2099U) {
    ESP_LOGW(kLogTag, "reject invalid rtc write request");
    return false;
  }

  const uint16_t year_base = date_time.year >= 2000U ? 2000U : 1900U;
  const bool century_flag = year_base == 1900U;
  const uint8_t year_short = static_cast<uint8_t>(date_time.year - year_base);

  const uint8_t payload[] = {
      static_cast<uint8_t>(encode_bcd(date_time.second) & kMaskSeconds),
      static_cast<uint8_t>(encode_bcd(date_time.minute) & kMaskMinutes),
      static_cast<uint8_t>(encode_bcd(date_time.hour) & kMaskHours),
      static_cast<uint8_t>(encode_bcd(date_time.day) & kMaskDay),
      static_cast<uint8_t>(encode_bcd(date_time.weekday) & kMaskWeekday),
      static_cast<uint8_t>((encode_bcd(date_time.month) & kMaskMonth) |
                           (century_flag ? kMaskCentury : 0U)),
      encode_bcd(year_short),
  };

  if (!write_registers(kRegSeconds, payload, sizeof(payload))) {
    ESP_LOGW(kLogTag, "failed to write rtc datetime registers");
    return false;
  }

  ESP_LOGI(kLogTag,
           "rtc write: %04u-%02u-%02u %02u:%02u:%02u weekday=%u",
           static_cast<unsigned>(date_time.year),
           static_cast<unsigned>(date_time.month),
           static_cast<unsigned>(date_time.day),
           static_cast<unsigned>(date_time.hour),
           static_cast<unsigned>(date_time.minute),
           static_cast<unsigned>(date_time.second),
           static_cast<unsigned>(date_time.weekday));
  return true;
}

}  // namespace twatch::bsp
