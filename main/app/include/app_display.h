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

bool app_display_start();
bool app_display_show_watchface(const char* reason);
bool app_display_show_power_menu(const char* reason);
bool app_display_show_settings(const char* reason);
bool app_display_note_sleep(const char* reason);
bool app_display_notify_touch_interrupt(uint32_t tick, uint32_t level);
bool app_display_update_power_summary(const DisplayPowerSummary& summary, const char* reason);
bool app_display_update_time_summary(const DisplayTimeSummary& summary, const char* reason);
bool app_display_notify_rtc_set_failed(const char* reason);

}  // namespace twatch::app
