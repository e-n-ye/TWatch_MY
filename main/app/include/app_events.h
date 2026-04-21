#pragma once

#include <cstdint>

namespace twatch::app {

enum class SystemMessage : uint8_t {
  BootCompleted,
  RtcPollRequested,
  RtcSetRequested,
  HapticRequested,
  WakeRequest,
  SleepRequest,
  SleepEntered,
  TouchInterruptDetected,
  RtcInterruptDetected,
  PmuInterruptDetected,
  MotionInterruptDetected,
  ButtonStateChanged,
  UiActionRequested,
  BusTransactionCompleted,
};

enum class SystemPowerState : uint8_t {
  Running,
  GoingToSleep,
  Sleeping,
  Waking,
};

struct SystemEvent {
  SystemMessage id;
  uint32_t tick;
  uint32_t value;
};

enum class ButtonSource : uint8_t {
  Unknown = 0,
  PmuPek = 1,
};

enum class ButtonAction : uint8_t {
  None = 0,
  Pressed = 1,
  Released = 2,
  ShortPress = 3,
  LongPress = 4,
};

enum class UiAction : uint8_t {
  None = 0,
  PowerMenuCancel = 1,
  PowerMenuRestart = 2,
  PowerMenuPowerOff = 3,
  NavigateBack = 4,
  OpenSettings = 5,
};

enum class HapticPattern : uint8_t {
  None = 0,
  TouchClick = 1,
  SwipeBack = 2,
  ButtonShortPress = 3,
  ButtonLongPress = 4,
  PowerOff = 5,
};

constexpr uint16_t kRtcSetYearBase = 2020U;
constexpr uint16_t kRtcSetYearMax = 2147U;

constexpr uint32_t encode_button_value(ButtonSource source, ButtonAction action) {
  return (static_cast<uint32_t>(source) << 16) | static_cast<uint32_t>(action);
}

constexpr ButtonSource decode_button_source(uint32_t value) {
  return static_cast<ButtonSource>((value >> 16) & 0xFFU);
}

constexpr ButtonAction decode_button_action(uint32_t value) {
  return static_cast<ButtonAction>(value & 0xFFU);
}

constexpr uint32_t encode_ui_action(UiAction action) {
  return static_cast<uint32_t>(action);
}

constexpr UiAction decode_ui_action(uint32_t value) {
  return static_cast<UiAction>(value & 0xFFU);
}

constexpr uint32_t encode_haptic_pattern(HapticPattern pattern) {
  return static_cast<uint32_t>(pattern);
}

constexpr HapticPattern decode_haptic_pattern(uint32_t value) {
  return static_cast<HapticPattern>(value & 0xFFU);
}

constexpr uint32_t encode_rtc_set_request_value(uint16_t year,
                                                uint8_t month,
                                                uint8_t day,
                                                uint8_t hour,
                                                uint8_t minute) {
  const uint32_t year_offset = static_cast<uint32_t>(year - kRtcSetYearBase) & 0x7FU;
  return (year_offset << 20) |
         ((static_cast<uint32_t>(month) & 0x0FU) << 16) |
         ((static_cast<uint32_t>(day) & 0x1FU) << 11) |
         ((static_cast<uint32_t>(hour) & 0x1FU) << 6) |
         (static_cast<uint32_t>(minute) & 0x3FU);
}

constexpr uint16_t decode_rtc_set_request_year(uint32_t value) {
  return static_cast<uint16_t>(kRtcSetYearBase + ((value >> 20) & 0x7FU));
}

constexpr uint8_t decode_rtc_set_request_month(uint32_t value) {
  return static_cast<uint8_t>((value >> 16) & 0x0FU);
}

constexpr uint8_t decode_rtc_set_request_day(uint32_t value) {
  return static_cast<uint8_t>((value >> 11) & 0x1FU);
}

constexpr uint8_t decode_rtc_set_request_hour(uint32_t value) {
  return static_cast<uint8_t>((value >> 6) & 0x1FU);
}

constexpr uint8_t decode_rtc_set_request_minute(uint32_t value) {
  return static_cast<uint8_t>(value & 0x3FU);
}

}  // namespace twatch::app
