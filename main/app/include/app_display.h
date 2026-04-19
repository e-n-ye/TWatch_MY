#pragma once

#include <cstdint>

namespace twatch::app {

bool app_display_start();
bool app_display_show_watchface(const char* reason);
bool app_display_show_power_menu(const char* reason);
bool app_display_note_sleep(const char* reason);
bool app_display_notify_touch_interrupt(uint32_t tick, uint32_t level);

}  // namespace twatch::app
