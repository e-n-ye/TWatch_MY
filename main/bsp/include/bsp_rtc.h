#pragma once

#include <cstdint>

namespace twatch::bsp {

enum class RtcInitStatus : uint8_t {
  Ok,
  NotReady,
  NotFound,
  TransportError,
};

struct RtcDateTime {
  bool clock_integrity_valid;
  uint16_t year;
  uint8_t month;
  uint8_t day;
  uint8_t weekday;
  uint8_t hour;
  uint8_t minute;
  uint8_t second;
};

RtcInitStatus rtc_init();
bool rtc_is_ready();
bool rtc_read_time(RtcDateTime* date_time);
bool rtc_write_time(const RtcDateTime& date_time);

}  // namespace twatch::bsp
