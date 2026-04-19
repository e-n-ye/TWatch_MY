#pragma once

#include <cstdint>

namespace twatch::app {

enum class SystemMessage : uint8_t {
  BootCompleted,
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
};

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

}  // namespace twatch::app
