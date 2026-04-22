#include "app_system_task.h"

#include <cstdio>

#include <esp_log.h>
#include <esp_system.h>

#include "bsp_board.h"
#include "bsp_bma423.h"
#include "bsp_drv2605.h"
#include "bsp_pmu.h"
#include "calendar_utils.h"
#include "display/display_facade.h"

namespace {

constexpr char kLogTag[] = "app_system";
constexpr uint32_t kQueueDepth = 8;
constexpr uint32_t kStackBytes = 4096;
constexpr UBaseType_t kPriority = 5;
constexpr TickType_t kPmuPollIntervalTicks = pdMS_TO_TICKS(1000);
constexpr TickType_t kRtcPollIntervalTicks = pdMS_TO_TICKS(1000);
constexpr uint32_t kPmuDebugPollModulo = 5;
constexpr uint16_t kBatteryAbsentMvThreshold = 1000;
constexpr TickType_t kPowerActionFlushDelayTicks = pdMS_TO_TICKS(80);
constexpr TickType_t kPowerOffHapticSettleTicks = pdMS_TO_TICKS(350);

const char* button_source_name(twatch::app::ButtonSource source) {
  switch (source) {
    case twatch::app::ButtonSource::PmuPek:
      return "pmu_pek";
    default:
      return "unknown";
  }
}

const char* button_action_name(twatch::app::ButtonAction action) {
  switch (action) {
    case twatch::app::ButtonAction::Pressed:
      return "pressed";
    case twatch::app::ButtonAction::Released:
      return "released";
    case twatch::app::ButtonAction::ShortPress:
      return "short_press";
    case twatch::app::ButtonAction::LongPress:
      return "long_press";
    default:
      return "none";
  }
}

const char* foreground_screen_name(twatch::app::ForegroundScreen screen) {
  switch (screen) {
    case twatch::app::ForegroundScreen::Watchface:
      return "watchface";
    case twatch::app::ForegroundScreen::AppOrMenu:
      return "app_or_menu";
    case twatch::app::ForegroundScreen::PowerMenu:
      return "power_menu";
    case twatch::app::ForegroundScreen::Settings:
      return "settings";
    default:
      return "unknown";
  }
}

const char* system_power_state_name(twatch::app::SystemPowerState state) {
  switch (state) {
    case twatch::app::SystemPowerState::Running:
      return "running";
    case twatch::app::SystemPowerState::GoingToSleep:
      return "going_to_sleep";
    case twatch::app::SystemPowerState::Sleeping:
      return "sleeping";
    case twatch::app::SystemPowerState::Waking:
      return "waking";
    default:
      return "unknown";
  }
}

const char* pmu_charge_state_name(twatch::bsp::PmuChargeState state) {
  switch (state) {
    case twatch::bsp::PmuChargeState::Trickle:
      return "trickle";
    case twatch::bsp::PmuChargeState::PreCharge:
      return "pre_charge";
    case twatch::bsp::PmuChargeState::ConstantCurrent:
      return "constant_current";
    case twatch::bsp::PmuChargeState::ConstantVoltage:
      return "constant_voltage";
    case twatch::bsp::PmuChargeState::ChargeDone:
      return "charge_done";
    case twatch::bsp::PmuChargeState::Stop:
      return "stop";
    case twatch::bsp::PmuChargeState::Discharging:
      return "discharging";
    default:
      return "unknown";
  }
}

bool pmu_status_equal(const twatch::bsp::PmuPowerStatus& lhs,
                      const twatch::bsp::PmuPowerStatus& rhs) {
  return lhs.battery_present == rhs.battery_present &&
         lhs.battery_active == rhs.battery_active &&
         lhs.vbus_good == rhs.vbus_good &&
         lhs.vbus_present == rhs.vbus_present &&
         lhs.charging == rhs.charging &&
         lhs.discharge_active == rhs.discharge_active &&
         lhs.power_on == rhs.power_on &&
         lhs.charge_done == rhs.charge_done &&
         lhs.battery_voltage_valid == rhs.battery_voltage_valid;
}

bool display_power_summary_equal(const twatch::app::DisplayPowerSummary& lhs,
                                 const twatch::app::DisplayPowerSummary& rhs) {
  return lhs.battery_present == rhs.battery_present &&
         lhs.external_power_present == rhs.external_power_present &&
         lhs.charging == rhs.charging &&
         lhs.charge_done == rhs.charge_done &&
         lhs.battery_percent == rhs.battery_percent;
}

bool rtc_time_equal(const twatch::bsp::RtcDateTime& lhs,
                    const twatch::bsp::RtcDateTime& rhs) {
  return lhs.clock_integrity_valid == rhs.clock_integrity_valid &&
         lhs.year == rhs.year &&
         lhs.month == rhs.month &&
         lhs.day == rhs.day &&
         lhs.weekday == rhs.weekday &&
         lhs.hour == rhs.hour &&
         lhs.minute == rhs.minute &&
         lhs.second == rhs.second;
}

bool display_time_summary_equal(const twatch::app::DisplayTimeSummary& lhs,
                                const twatch::app::DisplayTimeSummary& rhs) {
  return lhs.valid == rhs.valid &&
         lhs.year == rhs.year &&
         lhs.month == rhs.month &&
         lhs.day == rhs.day &&
         lhs.hour == rhs.hour &&
         lhs.minute == rhs.minute &&
         lhs.second == rhs.second;
}

const char* ui_action_name(twatch::app::UiAction action) {
  switch (action) {
    case twatch::app::UiAction::NavigateBack:
      return "navigate_back";
    case twatch::app::UiAction::PowerMenuCancel:
      return "power_menu_cancel";
    case twatch::app::UiAction::PowerMenuRestart:
      return "power_menu_restart";
    case twatch::app::UiAction::PowerMenuPowerOff:
      return "power_menu_power_off";
    case twatch::app::UiAction::OpenSettings:
      return "open_settings";
    default:
      return "none";
  }
}

const char* haptic_pattern_name(twatch::app::HapticPattern pattern) {
  switch (pattern) {
    case twatch::app::HapticPattern::TouchClick:
      return "touch_click";
    case twatch::app::HapticPattern::SwipeBack:
      return "swipe_back";
    case twatch::app::HapticPattern::ButtonShortPress:
      return "button_short_press";
    case twatch::app::HapticPattern::ButtonLongPress:
      return "button_long_press";
    case twatch::app::HapticPattern::PowerOff:
      return "power_off";
    default:
      return "none";
  }
}

const char* motion_irq_result_name(const twatch::bsp::Bma423IrqStatus& irq_status) {
  if (irq_status.any_motion) {
    return "any_motion";
  }
  if (irq_status.double_tap) {
    return "double_tap";
  }
  if (irq_status.tilt) {
    return "tilt";
  }
  if (irq_status.step_counter) {
    return "step_counter";
  }
  if (irq_status.accel_data_ready) {
    return "accel_data_ready";
  }
  if (irq_status.status_data_ready) {
    return "status_data_ready";
  }
  return "none";
}

uint8_t haptic_pattern_effect_id(twatch::app::HapticPattern pattern) {
  switch (pattern) {
    case twatch::app::HapticPattern::TouchClick:
      return 24U;   // Sharp Tick 1 - 100%
    case twatch::app::HapticPattern::SwipeBack:
      return 11U;   // Double Click 1 - 60%
    case twatch::app::HapticPattern::ButtonShortPress:
      return 17U;   // Strong Click 1 - 100%
    case twatch::app::HapticPattern::ButtonLongPress:
      return 47U;   // Buzz 1 - 100%
    case twatch::app::HapticPattern::PowerOff:
      return 118U;  // Long buzz for stopping - 100%
    default:
      return 0U;
  }
}

bool decode_rtc_set_request(uint32_t value, twatch::bsp::RtcDateTime* date_time) {
  if (date_time == nullptr) {
    return false;
  }

  const uint16_t year = twatch::app::decode_rtc_set_request_year(value);
  const uint8_t month = twatch::app::decode_rtc_set_request_month(value);
  const uint8_t day = twatch::app::decode_rtc_set_request_day(value);
  const uint8_t hour = twatch::app::decode_rtc_set_request_hour(value);
  const uint8_t minute = twatch::app::decode_rtc_set_request_minute(value);

  if (year < twatch::app::kRtcSetYearBase || year > twatch::app::kRtcSetYearMax ||
      !twatch::utils::is_valid_date(year, month, day) || hour > 23U || minute > 59U) {
    return false;
  }

  date_time->clock_integrity_valid = true;
  date_time->year = year;
  date_time->month = month;
  date_time->day = day;
  date_time->weekday = twatch::utils::weekday_from_date(year, month, day);
  date_time->hour = hour;
  date_time->minute = minute;
  date_time->second = 0U;
  return true;
}

bool rtc_set_verify_match(const twatch::bsp::RtcDateTime& expected,
                          const twatch::bsp::RtcDateTime& actual) {
  return actual.clock_integrity_valid &&
         actual.year == expected.year &&
         actual.month == expected.month &&
         actual.day == expected.day &&
         actual.weekday == expected.weekday &&
         actual.hour == expected.hour &&
         actual.minute == expected.minute &&
         actual.second <= 1U;
}

}  // namespace

namespace twatch::app {

SystemTask& system_task() {
  static SystemTask instance;
  return instance;
}

void SystemTask::start() {
  if (queue_ == nullptr) {
    queue_ = xQueueCreate(kQueueDepth, sizeof(SystemEvent));
    if (queue_ == nullptr) {
      ESP_LOGE(kLogTag, "failed to create system queue");
      return;
    }
  }

  button_core_init(&pmu_button_);

  if (rtc_poll_timer_ == nullptr) {
    rtc_poll_timer_ =
        xTimerCreate("rtc_poll", kRtcPollIntervalTicks, pdTRUE, this, &SystemTask::rtc_poll_timer_cb);
    if (rtc_poll_timer_ == nullptr) {
      ESP_LOGE(kLogTag, "failed to create rtc poll timer");
    }
  }

  if (task_handle_ == nullptr) {
    const BaseType_t result = xTaskCreate(&SystemTask::task_entry,
                                          "app_system",
                                          kStackBytes,
                                          this,
                                          kPriority,
                                          &task_handle_);
    if (result != pdPASS) {
      task_handle_ = nullptr;
      ESP_LOGE(kLogTag, "failed to create system task");
    }
  }
}

void SystemTask::rtc_poll_timer_cb(TimerHandle_t timer) {
  auto* self = static_cast<SystemTask*>(pvTimerGetTimerID(timer));
  if (self == nullptr) {
    return;
  }

  const SystemEvent event {
      SystemMessage::RtcPollRequested,
      static_cast<uint32_t>(xTaskGetTickCount()),
      0,
  };
  if (!self->post(event, 0)) {
    ESP_LOGW(kLogTag, "failed to enqueue rtc poll request");
  }
}

bool SystemTask::post(const SystemEvent& event, TickType_t timeout_ticks) {
  if (queue_ == nullptr) {
    return false;
  }

  return xQueueSend(queue_, &event, timeout_ticks) == pdTRUE;
}

bool SystemTask::post_from_isr(const SystemEvent& event,
                               BaseType_t* higher_priority_task_woken) {
  if (queue_ == nullptr) {
    return false;
  }

  return xQueueSendFromISR(queue_, &event, higher_priority_task_woken) == pdTRUE;
}

void SystemTask::task_entry(void* context) {
  auto* self = static_cast<SystemTask*>(context);
  self->run();
}

void SystemTask::enqueue_button_action(ButtonSource source,
                                       ButtonAction action,
                                       uint32_t tick) {
  const SystemEvent event {
      SystemMessage::ButtonStateChanged,
      tick,
      encode_button_value(source, action),
  };

  if (!post(event, 0)) {
    ESP_LOGW(kLogTag,
             "failed to enqueue button action: source=%s action=%s",
             button_source_name(source),
             button_action_name(action));
  }
}

void SystemTask::set_power_state(SystemPowerState next_state, const char* reason) {
  if (power_state_ == next_state) {
    return;
  }

  ESP_LOGI(kLogTag,
           "power state transition: %s -> %s reason=%s",
           system_power_state_name(power_state_),
           system_power_state_name(next_state),
           reason);
  power_state_ = next_state;
}

void SystemTask::play_haptic_pattern(HapticPattern pattern, const char* reason) {
  if (!bsp::drv2605_is_ready()) {
    return;
  }

  const uint8_t effect_id = haptic_pattern_effect_id(pattern);
  if (effect_id == 0U) {
    return;
  }

  if (!bsp::drv2605_play_effect(effect_id)) {
    ESP_LOGW(kLogTag,
             "failed to trigger haptic: pattern=%s effect=%u reason=%s",
             haptic_pattern_name(pattern),
             static_cast<unsigned>(effect_id),
             reason != nullptr ? reason : "none");
    return;
  }

  ESP_LOGI(kLogTag,
           "haptic requested: pattern=%s effect=%u reason=%s",
           haptic_pattern_name(pattern),
           static_cast<unsigned>(effect_id),
           reason != nullptr ? reason : "none");
}

void SystemTask::log_pmu_debug_snapshot(const char* reason) {
  bsp::PmuDebugSnapshot snapshot {};
  if (!bsp::pmu_read_debug_snapshot(&snapshot)) {
    ESP_LOGW(kLogTag, "failed to read pmu debug snapshot: reason=%s", reason);
    return;
  }

  ESP_LOGI(kLogTag,
           "pmu debug: reason=%s status1=0x%02x status2=0x%02x adc=0x%02x bat_det=0x%02x irq_en=[0x%02x 0x%02x 0x%02x] battery_pct_raw=0x%02x",
           reason,
           snapshot.status1,
           snapshot.status2,
           snapshot.adc_channel_ctrl,
           snapshot.battery_detect_ctrl,
           snapshot.irq_enable1,
           snapshot.irq_enable2,
           snapshot.irq_enable3,
           snapshot.battery_percent_raw);
}

bool SystemTask::effective_battery_present() const {
  if (pmu_status_valid_ &&
      pmu_status_.vbus_present &&
      pmu_status_.battery_voltage_valid &&
      pmu_status_.battery_mv < kBatteryAbsentMvThreshold) {
    return false;
  }
  if (pmu_battery_present_latched_valid_) {
    return pmu_battery_present_latched_;
  }
  return pmu_status_.battery_present;
}

void SystemTask::publish_pmu_display_summary(const char* reason) {
  if (!pmu_status_valid_) {
    return;
  }

  const DisplayPowerSummary summary {
      effective_battery_present(),
      pmu_status_.vbus_present,
      pmu_status_.charging,
      pmu_status_.charge_done,
      pmu_status_.battery_percent,
  };
  if (display_power_summary_valid_ &&
      display_power_summary_equal(last_display_power_summary_, summary)) {
    return;
  }

  last_display_power_summary_ = summary;
  display_power_summary_valid_ = true;
  if (!display::update_power_summary(summary, reason)) {
    ESP_LOGW(kLogTag, "failed to publish power summary to display: reason=%s", reason);
  }
}

void SystemTask::refresh_pmu_power_status(const char* reason, bool log_unchanged) {
  bsp::PmuPowerStatus next_status {};
  if (!bsp::pmu_read_power_status(&next_status)) {
    ESP_LOGW(kLogTag, "failed to refresh pmu power status: reason=%s", reason);
    return;
  }

  const bool changed = !pmu_status_valid_ || !pmu_status_equal(pmu_status_, next_status);
  pmu_status_ = next_status;
  pmu_status_valid_ = true;
  if (!pmu_battery_present_latched_valid_) {
    pmu_battery_present_latched_ = pmu_status_.battery_present;
    pmu_battery_present_latched_valid_ = true;
  } else if (!pmu_status_.battery_present) {
    // AXP2101 battery-present snapshot can drift back to "present" under USB-only power.
    // Treat an explicit "battery absent" snapshot as authoritative for the app-owned latch.
    pmu_battery_present_latched_ = false;
  }

  if (!changed) {
    publish_pmu_display_summary(reason);
    if (log_unchanged && reason != nullptr) {
      ESP_LOGI(kLogTag,
               "pmu state sync: reason=%s unchanged battery=%d%% batt_valid=%u vbus=%umV charging=%u present=%u external=%u",
               reason,
               static_cast<int>(pmu_status_.battery_percent),
               static_cast<unsigned>(pmu_status_.battery_voltage_valid),
               static_cast<unsigned>(pmu_status_.vbus_mv),
               static_cast<unsigned>(pmu_status_.charging),
               static_cast<unsigned>(pmu_status_.battery_present),
               static_cast<unsigned>(pmu_status_.vbus_present));
    }
    return;
  }

  publish_pmu_display_summary(reason);

  ESP_LOGI(kLogTag,
           "pmu state updated: reason=%s raw=0x%04x battery_present=%u battery_effective=%u battery_active=%u vbus_good=%u vbus_present=%u charging=%u charge_done=%u charge_state=%s batt_valid=%u batt=%umV vbus=%umV battery_pct=%d",
           reason,
           static_cast<unsigned>(pmu_status_.raw_status),
           static_cast<unsigned>(pmu_status_.battery_present),
           static_cast<unsigned>(effective_battery_present()),
           static_cast<unsigned>(pmu_status_.battery_active),
           static_cast<unsigned>(pmu_status_.vbus_good),
           static_cast<unsigned>(pmu_status_.vbus_present),
           static_cast<unsigned>(pmu_status_.charging),
           static_cast<unsigned>(pmu_status_.charge_done),
           pmu_charge_state_name(pmu_status_.charge_state),
           static_cast<unsigned>(pmu_status_.battery_voltage_valid),
           static_cast<unsigned>(pmu_status_.battery_mv),
           static_cast<unsigned>(pmu_status_.vbus_mv),
           static_cast<int>(pmu_status_.battery_percent));
}

bool SystemTask::start_rtc_poll_timer() {
  if (rtc_poll_timer_ == nullptr) {
    return false;
  }
  if (xTimerIsTimerActive(rtc_poll_timer_) != pdFALSE) {
    return true;
  }
  if (xTimerStart(rtc_poll_timer_, pdMS_TO_TICKS(10)) != pdPASS) {
    ESP_LOGW(kLogTag, "failed to start rtc poll timer");
    return false;
  }
  return true;
}

void SystemTask::publish_rtc_display_summary(const char* reason) {
  const DisplayTimeSummary summary {
      rtc_time_valid_ && rtc_time_.clock_integrity_valid,
      static_cast<uint16_t>(rtc_time_valid_ ? rtc_time_.year : 0U),
      static_cast<uint8_t>(rtc_time_valid_ ? rtc_time_.month : 0U),
      static_cast<uint8_t>(rtc_time_valid_ ? rtc_time_.day : 0U),
      static_cast<uint8_t>(rtc_time_valid_ ? rtc_time_.hour : 0U),
      static_cast<uint8_t>(rtc_time_valid_ ? rtc_time_.minute : 0U),
      static_cast<uint8_t>(rtc_time_valid_ ? rtc_time_.second : 0U),
  };
  if (display_time_summary_valid_ &&
      display_time_summary_equal(last_display_time_summary_, summary)) {
    return;
  }

  last_display_time_summary_ = summary;
  display_time_summary_valid_ = true;
  if (!display::update_time_summary(summary, reason)) {
    ESP_LOGW(kLogTag, "failed to publish time summary to display: reason=%s", reason);
  }
}

void SystemTask::refresh_rtc_time(const char* reason) {
  if (!bsp::rtc_is_ready()) {
    const bool changed = rtc_time_valid_;
    rtc_time_valid_ = false;
    publish_rtc_display_summary(reason);
    if (changed) {
      ESP_LOGW(kLogTag, "rtc unavailable: reason=%s", reason);
    }
    return;
  }

  bsp::RtcDateTime next_time {};
  if (!bsp::rtc_read_time(&next_time)) {
    ESP_LOGW(kLogTag, "failed to refresh rtc time: reason=%s", reason);
    return;
  }

  const bool changed = !rtc_time_valid_ || !rtc_time_equal(rtc_time_, next_time);
  rtc_time_ = next_time;
  rtc_time_valid_ = true;
  publish_rtc_display_summary(reason);

  if (!changed) {
    return;
  }

  char time_buffer[32] = {};
  std::snprintf(time_buffer,
                sizeof(time_buffer),
                "%04u-%02u-%02u %02u:%02u:%02u",
                static_cast<unsigned>(rtc_time_.year),
                static_cast<unsigned>(rtc_time_.month),
                static_cast<unsigned>(rtc_time_.day),
                static_cast<unsigned>(rtc_time_.hour),
                static_cast<unsigned>(rtc_time_.minute),
                static_cast<unsigned>(rtc_time_.second));
  ESP_LOGI(kLogTag,
           "rtc time updated: reason=%s valid=%u value=%s",
           reason,
           static_cast<unsigned>(rtc_time_.clock_integrity_valid),
           time_buffer);
}

void SystemTask::handle_motion_interrupt(uint32_t gpio_level, const char* reason) {
  if (!bsp::bma423_is_ready()) {
    ESP_LOGW(kLogTag,
             "motion interrupt received while bma423 not ready: reason=%s level=%lu",
             reason != nullptr ? reason : "none",
             static_cast<unsigned long>(gpio_level));
    return;
  }

  bsp::Bma423IrqStatus irq_status {};
  const bool irq_ok = bsp::bma423_read_irq_status(&irq_status);
  bsp::Bma423AccelSample accel {};
  const bool accel_ok = bsp::bma423_read_accel(&accel);

  ESP_LOGI(kLogTag,
           "motion interrupt: reason=%s level=%lu irq_ok=%u irq_raw=0x%04x status=0x%02x result=%s data_ready=%u status_drdy=%u any_motion=%u tilt=%u double_tap=%u step=%u error=%u accel_ok=%u accel_mg=[%d %d %d]",
           reason != nullptr ? reason : "none",
           static_cast<unsigned long>(gpio_level),
           static_cast<unsigned>(irq_ok),
           static_cast<unsigned>(irq_ok ? irq_status.raw : 0U),
           static_cast<unsigned>(irq_ok ? irq_status.status_raw : 0U),
           irq_ok ? motion_irq_result_name(irq_status) : "none",
           static_cast<unsigned>(irq_ok ? irq_status.accel_data_ready : 0U),
           static_cast<unsigned>(irq_ok ? irq_status.status_data_ready : 0U),
           static_cast<unsigned>(irq_ok ? irq_status.any_motion : 0U),
           static_cast<unsigned>(irq_ok ? irq_status.tilt : 0U),
           static_cast<unsigned>(irq_ok ? irq_status.double_tap : 0U),
           static_cast<unsigned>(irq_ok ? irq_status.step_counter : 0U),
           static_cast<unsigned>(irq_ok ? irq_status.error : 0U),
           static_cast<unsigned>(accel_ok),
           static_cast<int>(accel_ok ? accel.x_mg : 0),
           static_cast<int>(accel_ok ? accel.y_mg : 0),
           static_cast<int>(accel_ok ? accel.z_mg : 0));
}

void SystemTask::wake_to_watchface(const char* reason) {
  set_power_state(SystemPowerState::Waking, reason);
  foreground_screen_ = ForegroundScreen::Watchface;
  bsp::board_backlight_set(true);
  set_power_state(SystemPowerState::Running, reason);
  display::show_watchface(reason);
  ESP_LOGI(kLogTag, "wake to watchface: reason=%s", reason);
}

void SystemTask::sleep_from_watchface(const char* reason) {
  set_power_state(SystemPowerState::GoingToSleep, reason);
  bsp::board_backlight_set(false);
  set_power_state(SystemPowerState::Sleeping, reason);
  foreground_screen_ = ForegroundScreen::Watchface;
  display::show_screen_off(reason);
  ESP_LOGI(kLogTag, "enter sleep: reason=%s", reason);
}

void SystemTask::return_to_watchface_from_foreground(const char* reason) {
  foreground_screen_ = ForegroundScreen::Watchface;
  if (!bsp::board_backlight_is_enabled()) {
    bsp::board_backlight_set(true);
  }
  set_power_state(SystemPowerState::Running, reason);
  display::show_watchface(reason);
  ESP_LOGI(kLogTag, "return to watchface: reason=%s", reason);
}

void SystemTask::enter_power_menu(const char* reason) {
  if (power_state_ == SystemPowerState::Sleeping) {
    ESP_LOGI(kLogTag, "ignore power menu while sleeping: reason=%s", reason);
    return;
  }

  foreground_screen_ = ForegroundScreen::PowerMenu;
  if (!bsp::board_backlight_is_enabled()) {
    bsp::board_backlight_set(true);
  }
  set_power_state(SystemPowerState::Running, reason);
  display::show_power_menu(reason);
  ESP_LOGI(kLogTag, "enter power menu: reason=%s", reason);
}

void SystemTask::enter_settings(const char* reason) {
  if (power_state_ == SystemPowerState::Sleeping) {
    ESP_LOGI(kLogTag, "ignore settings while sleeping: reason=%s", reason);
    return;
  }

  foreground_screen_ = ForegroundScreen::Settings;
  if (!bsp::board_backlight_is_enabled()) {
    bsp::board_backlight_set(true);
  }
  set_power_state(SystemPowerState::Running, reason);
  display::show_settings(reason);
  ESP_LOGI(kLogTag, "enter settings: reason=%s", reason);
}

void SystemTask::execute_restart_action(const char* reason) {
  ESP_LOGI(kLogTag, "execute restart: reason=%s", reason);
  foreground_screen_ = ForegroundScreen::Watchface;
  set_power_state(SystemPowerState::GoingToSleep, reason);
  bsp::board_backlight_set(false);
  display::show_screen_off(reason);
  vTaskDelay(kPowerActionFlushDelayTicks);
  esp_restart();
}

void SystemTask::execute_power_off_action(const char* reason) {
  ESP_LOGI(kLogTag, "execute power off: reason=%s", reason);
  foreground_screen_ = ForegroundScreen::Watchface;
  set_power_state(SystemPowerState::GoingToSleep, reason);
  bsp::board_backlight_set(false);
  display::show_screen_off(reason);
  play_haptic_pattern(HapticPattern::PowerOff, reason);
  vTaskDelay(kPowerOffHapticSettleTicks);

  if (bsp::pmu_shutdown()) {
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP_LOGW(kLogTag, "pmu shutdown returned unexpectedly: reason=%s", reason);
  } else {
    ESP_LOGE(kLogTag, "power off request failed: reason=%s", reason);
  }

  set_power_state(SystemPowerState::Running, "power_off_failed");
  bsp::board_backlight_set(true);
  display::show_power_menu("power_off_failed");
}

void SystemTask::execute_rtc_set_request(uint32_t value, const char* reason) {
  bsp::RtcDateTime requested_time {};
  if (!decode_rtc_set_request(value, &requested_time)) {
    ESP_LOGW(kLogTag, "reject rtc set request: reason=%s raw=0x%08lx",
             reason,
             static_cast<unsigned long>(value));
    display::notify_rtc_set_failed("rtc_invalid");
    return;
  }

  ESP_LOGI(kLogTag,
           "rtc set requested: reason=%s value=%04u-%02u-%02u %02u:%02u",
           reason,
           static_cast<unsigned>(requested_time.year),
           static_cast<unsigned>(requested_time.month),
           static_cast<unsigned>(requested_time.day),
           static_cast<unsigned>(requested_time.hour),
           static_cast<unsigned>(requested_time.minute));

  if (!bsp::rtc_write_time(requested_time)) {
    ESP_LOGW(kLogTag, "rtc write failed: reason=%s", reason);
    display::notify_rtc_set_failed("rtc_write_failed");
    return;
  }

  bsp::RtcDateTime verified_time {};
  if (!bsp::rtc_read_time(&verified_time) || !rtc_set_verify_match(requested_time, verified_time)) {
    ESP_LOGW(kLogTag, "rtc verify failed: reason=%s", reason);
    display::notify_rtc_set_failed("rtc_verify_failed");
    return;
  }

  rtc_time_ = verified_time;
  rtc_time_valid_ = true;
  publish_rtc_display_summary(reason);
  ESP_LOGI(kLogTag,
           "rtc set applied: reason=%s value=%04u-%02u-%02u %02u:%02u:%02u",
           reason,
           static_cast<unsigned>(verified_time.year),
           static_cast<unsigned>(verified_time.month),
           static_cast<unsigned>(verified_time.day),
           static_cast<unsigned>(verified_time.hour),
           static_cast<unsigned>(verified_time.minute),
           static_cast<unsigned>(verified_time.second));

  if (foreground_screen_ == ForegroundScreen::Settings) {
    return_to_watchface_from_foreground(reason);
  }
}

void SystemTask::handle_button_action(ButtonSource source, ButtonAction action) {
  if (source != ButtonSource::PmuPek) {
    return;
  }

  switch (action) {
    case ButtonAction::ShortPress:
      play_haptic_pattern(HapticPattern::ButtonShortPress, "pmu_pek_short_press");
      if (power_state_ == SystemPowerState::Sleeping) {
        wake_to_watchface("pmu_pek_short_press");
      } else if (foreground_screen_ == ForegroundScreen::Watchface) {
        sleep_from_watchface("pmu_pek_short_press");
      } else {
        return_to_watchface_from_foreground("pmu_pek_short_press");
      }
      break;
    case ButtonAction::LongPress:
      play_haptic_pattern(HapticPattern::ButtonLongPress, "pmu_pek_long_press");
      enter_power_menu("pmu_pek_long_press");
      break;
    default:
      break;
  }
}

void SystemTask::run() {
  ESP_LOGI(kLogTag, "system task started");

  while (true) {
    SystemEvent event {};
    if (xQueueReceive(queue_, &event, kPmuPollIntervalTicks) != pdTRUE) {
      refresh_pmu_power_status("pmu_periodic_poll", false);
      ++pmu_debug_poll_counter_;
      if ((pmu_debug_poll_counter_ % kPmuDebugPollModulo) == 0U) {
        log_pmu_debug_snapshot("pmu_periodic_poll");
      }
      continue;
    }

    switch (event.id) {
      case SystemMessage::BootCompleted:
        set_power_state(SystemPowerState::Running, "boot_complete");
        foreground_screen_ = ForegroundScreen::Watchface;
        bsp::board_backlight_set(true);
        display::show_watchface("boot_complete");
        refresh_pmu_power_status("boot_complete");
        start_rtc_poll_timer();
        refresh_rtc_time("boot_complete");
        log_pmu_debug_snapshot("boot_complete");
        ESP_LOGI(kLogTag, "boot complete");
        break;
      case SystemMessage::RtcPollRequested:
        refresh_rtc_time("rtc_periodic_poll");
        break;
      case SystemMessage::RtcSetRequested:
        execute_rtc_set_request(event.value, "rtc_set_requested");
        break;
      case SystemMessage::HapticRequested:
        play_haptic_pattern(decode_haptic_pattern(event.value), "display_haptic_request");
        break;
      case SystemMessage::WakeRequest:
        set_power_state(SystemPowerState::Waking, "wake_request");
        ESP_LOGI(kLogTag, "wake request");
        set_power_state(SystemPowerState::Running, "wake_request");
        break;
      case SystemMessage::SleepRequest:
        set_power_state(SystemPowerState::GoingToSleep, "sleep_request");
        ESP_LOGI(kLogTag, "sleep request");
        set_power_state(SystemPowerState::Sleeping, "sleep_request");
        break;
      case SystemMessage::SleepEntered:
        set_power_state(SystemPowerState::Sleeping, "sleep_entered");
        ESP_LOGI(kLogTag, "sleep entered");
        break;
      case SystemMessage::TouchInterruptDetected:
        if (power_state_ != SystemPowerState::Sleeping) {
          if (!display::notify_touch_interrupt(event.tick, event.value)) {
            ESP_LOGW(kLogTag, "failed to forward touch interrupt to display task");
          }
        }
        break;
      case SystemMessage::RtcInterruptDetected:
        ESP_LOGI(kLogTag, "rtc interrupt detected, level=%lu",
                 static_cast<unsigned long>(event.value));
        break;
      case SystemMessage::PmuInterruptDetected:
      {
        bsp::PmuIrqStatus irq_status {};
        if (!bsp::pmu_read_irq_status(&irq_status)) {
          ESP_LOGW(kLogTag, "event received: PMU interrupt but status read failed");
          break;
        }

        ESP_LOGI(kLogTag,
                 "pmu interrupt: raw=0x%06lx gpio_level=%lu pek=[press=%u release=%u short=%u long=%u] power=[bat_insert=%u bat_remove=%u vbus_insert=%u vbus_remove=%u chg_start=%u chg_done=%u]",
                 static_cast<unsigned long>(irq_status.raw),
                 static_cast<unsigned long>(event.value),
                 static_cast<unsigned>(irq_status.button_pressed),
                 static_cast<unsigned>(irq_status.button_released),
                 static_cast<unsigned>(irq_status.button_short_press),
                 static_cast<unsigned>(irq_status.button_long_press),
                 static_cast<unsigned>(irq_status.battery_inserted),
                 static_cast<unsigned>(irq_status.battery_removed),
                 static_cast<unsigned>(irq_status.vbus_inserted),
                 static_cast<unsigned>(irq_status.vbus_removed),
                 static_cast<unsigned>(irq_status.charge_started),
                 static_cast<unsigned>(irq_status.charge_done));

        if (irq_status.button_pressed) {
          if (button_core_update(&pmu_button_, true) == BUTTON_CORE_EVENT_PRESSED) {
            enqueue_button_action(ButtonSource::PmuPek, ButtonAction::Pressed, event.tick);
          }
        }
        if (irq_status.button_released) {
          if (button_core_update(&pmu_button_, false) == BUTTON_CORE_EVENT_RELEASED) {
            enqueue_button_action(ButtonSource::PmuPek, ButtonAction::Released, event.tick);
          }
        }
        if (irq_status.button_short_press) {
          enqueue_button_action(ButtonSource::PmuPek, ButtonAction::ShortPress, event.tick);
        }
        if (irq_status.button_long_press) {
          enqueue_button_action(ButtonSource::PmuPek, ButtonAction::LongPress, event.tick);
        }

        if (irq_status.battery_inserted) {
          pmu_battery_present_latched_ = true;
          pmu_battery_present_latched_valid_ = true;
        } else if (irq_status.battery_removed) {
          pmu_battery_present_latched_ = false;
          pmu_battery_present_latched_valid_ = true;
        }

        refresh_pmu_power_status("pmu_interrupt");
        log_pmu_debug_snapshot("pmu_interrupt");

        if (!bsp::pmu_clear_irq_status()) {
          ESP_LOGW(kLogTag, "event received: PMU interrupt but clear failed");
        }
        break;
      }
      case SystemMessage::MotionInterruptDetected:
        handle_motion_interrupt(event.value, "motion_interrupt");
        break;
      case SystemMessage::ButtonStateChanged:
      {
        const auto source = decode_button_source(event.value);
        const auto action = decode_button_action(event.value);
        ESP_LOGI(kLogTag,
                 "button action: source=%s action=%s power=%s foreground=%s",
                 button_source_name(source),
                 button_action_name(action),
                 system_power_state_name(power_state_),
                 foreground_screen_name(foreground_screen_));
        handle_button_action(source, action);
        break;
      }
      case SystemMessage::UiActionRequested:
      {
        const auto action = decode_ui_action(event.value);
        ESP_LOGI(kLogTag, "ui action requested: action=%s", ui_action_name(action));
        switch (action) {
          case UiAction::NavigateBack:
            if (foreground_screen_ != ForegroundScreen::Watchface) {
              return_to_watchface_from_foreground("ui_navigate_back");
            } else {
              ESP_LOGI(kLogTag, "ignore navigate back on watchface");
            }
            break;
          case UiAction::OpenSettings:
            enter_settings("ui_open_settings");
            break;
          case UiAction::PowerMenuCancel:
            return_to_watchface_from_foreground("power_menu_cancel");
            break;
          case UiAction::PowerMenuRestart:
            execute_restart_action("power_menu_restart");
            break;
          case UiAction::PowerMenuPowerOff:
            execute_power_off_action("power_menu_power_off");
            break;
          default:
            break;
        }
        break;
      }
      case SystemMessage::BusTransactionCompleted:
        ESP_LOGI(kLogTag, "bus transaction completed");
        break;
      default:
        break;
    }
  }
}

}  // namespace twatch::app
