#pragma once

#include "display/display_contracts.h"

namespace twatch::app::display {

bool start();
bool show_watchface(const char* reason);
bool show_power_menu(const char* reason);
bool show_settings(const char* reason);
bool show_screen_off(const char* reason);
bool notify_touch_interrupt(uint32_t tick, uint32_t level);
bool update_power_summary(const twatch::app::DisplayPowerSummary& summary, const char* reason);
bool update_time_summary(const twatch::app::DisplayTimeSummary& summary, const char* reason);
bool notify_rtc_set_failed(const char* reason);

}  // namespace twatch::app::display
