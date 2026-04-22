#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <freertos/timers.h>

#include "app_events.h"
#include "button_core.h"
#include "bsp_pmu.h"
#include "bsp_rtc.h"
#include "display/display_contracts.h"

namespace twatch::app {

enum class ForegroundScreen : uint8_t {
  Watchface = 0,
  AppOrMenu = 1,
  PowerMenu = 2,
  Settings = 3,
};

class SystemTask {
 public:
  void start();
  bool post(const SystemEvent& event, TickType_t timeout_ticks = 0);
  bool post_from_isr(const SystemEvent& event, BaseType_t* higher_priority_task_woken);

 private:
  static void task_entry(void* context);
  static void rtc_poll_timer_cb(TimerHandle_t timer);
  void enqueue_button_action(ButtonSource source, ButtonAction action, uint32_t tick);
  void set_power_state(SystemPowerState next_state, const char* reason);
  void wake_to_watchface(const char* reason);
  void sleep_from_watchface(const char* reason);
  void return_to_watchface_from_foreground(const char* reason);
  void enter_power_menu(const char* reason);
  void enter_settings(const char* reason);
  void execute_restart_action(const char* reason);
  void execute_power_off_action(const char* reason);
  void execute_rtc_set_request(uint32_t value, const char* reason);
  void handle_button_action(ButtonSource source, ButtonAction action);
  void play_haptic_pattern(HapticPattern pattern, const char* reason);
  void log_pmu_debug_snapshot(const char* reason);
  bool effective_battery_present() const;
  void publish_pmu_display_summary(const char* reason);
  void refresh_pmu_power_status(const char* reason, bool log_unchanged = true);
  bool start_rtc_poll_timer();
  void publish_rtc_display_summary(const char* reason);
  void refresh_rtc_time(const char* reason);
  void handle_motion_interrupt(uint32_t gpio_level, const char* reason);
  void run();

  QueueHandle_t queue_ = nullptr;
  TaskHandle_t task_handle_ = nullptr;
  TimerHandle_t rtc_poll_timer_ = nullptr;
  SystemPowerState power_state_ = SystemPowerState::Running;
  ForegroundScreen foreground_screen_ = ForegroundScreen::Watchface;
  button_core_t pmu_button_ {};
  bsp::PmuPowerStatus pmu_status_ {};
  bool pmu_status_valid_ = false;
  bsp::RtcDateTime rtc_time_ {};
  bool rtc_time_valid_ = false;
  bool pmu_battery_present_latched_ = false;
  bool pmu_battery_present_latched_valid_ = false;
  DisplayPowerSummary last_display_power_summary_ {};
  bool display_power_summary_valid_ = false;
  DisplayTimeSummary last_display_time_summary_ {};
  bool display_time_summary_valid_ = false;
  uint32_t pmu_debug_poll_counter_ = 0;
};

SystemTask& system_task();

}  // namespace twatch::app
