#pragma once

#include <cstdint>

namespace twatch::app {

struct DisplayPowerSummary {
  bool battery_present;
  bool external_power_present;
  bool charging;
  bool charge_done;
  int16_t battery_percent;
};

struct DisplayTimeSummary {
  bool valid;
  uint16_t year;
  uint8_t month;
  uint8_t day;
  uint8_t hour;
  uint8_t minute;
  uint8_t second;
};

enum class DisplayMessage : uint8_t {
  ShowWatchface,
  ShowPowerMenu,
  ShowSettings,
  ShowScreenOff,
  TouchInterrupt,
  UpdatePowerSummary,
  UpdateTimeSummary,
  RtcSetFailed,
};

struct DisplayEvent {
  DisplayMessage id;
  const char* reason;
  uint32_t value;
  DisplayPowerSummary power_summary;
  DisplayTimeSummary time_summary;
};

}  // namespace twatch::app
