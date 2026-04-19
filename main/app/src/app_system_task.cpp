#include "app_system_task.h"

#include <esp_log.h>

#include "app_display.h"
#include "bsp_board.h"
#include "bsp_pmu.h"

namespace {

constexpr char kLogTag[] = "app_system";
constexpr uint32_t kQueueDepth = 8;
constexpr uint32_t kStackBytes = 4096;
constexpr UBaseType_t kPriority = 5;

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
    default:
      return "unknown";
  }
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
    default:
      return "none";
  }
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

void SystemTask::wake_to_watchface(const char* reason) {
  power_state_ = SystemPowerState::Waking;
  foreground_screen_ = ForegroundScreen::Watchface;
  bsp::board_backlight_set(true);
  power_state_ = SystemPowerState::Running;
  app_display_show_watchface(reason);
  ESP_LOGI(kLogTag, "wake to watchface: reason=%s", reason);
}

void SystemTask::sleep_from_watchface(const char* reason) {
  power_state_ = SystemPowerState::GoingToSleep;
  bsp::board_backlight_set(false);
  power_state_ = SystemPowerState::Sleeping;
  foreground_screen_ = ForegroundScreen::Watchface;
  app_display_note_sleep(reason);
  ESP_LOGI(kLogTag, "enter sleep: reason=%s", reason);
}

void SystemTask::return_to_watchface_from_foreground(const char* reason) {
  foreground_screen_ = ForegroundScreen::Watchface;
  if (!bsp::board_backlight_is_enabled()) {
    bsp::board_backlight_set(true);
  }
  power_state_ = SystemPowerState::Running;
  app_display_show_watchface(reason);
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
  power_state_ = SystemPowerState::Running;
  app_display_show_power_menu(reason);
  ESP_LOGI(kLogTag, "enter power menu: reason=%s", reason);
}

void SystemTask::handle_button_action(ButtonSource source, ButtonAction action) {
  if (source != ButtonSource::PmuPek) {
    return;
  }

  switch (action) {
    case ButtonAction::ShortPress:
      if (power_state_ == SystemPowerState::Sleeping) {
        wake_to_watchface("pmu_pek_short_press");
      } else if (foreground_screen_ == ForegroundScreen::Watchface) {
        sleep_from_watchface("pmu_pek_short_press");
      } else {
        return_to_watchface_from_foreground("pmu_pek_short_press");
      }
      break;
    case ButtonAction::LongPress:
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
    if (xQueueReceive(queue_, &event, portMAX_DELAY) != pdTRUE) {
      continue;
    }

    switch (event.id) {
      case SystemMessage::BootCompleted:
        power_state_ = SystemPowerState::Running;
        foreground_screen_ = ForegroundScreen::Watchface;
        bsp::board_backlight_set(true);
        app_display_show_watchface("boot_complete");
        ESP_LOGI(kLogTag, "boot complete");
        break;
      case SystemMessage::WakeRequest:
        power_state_ = SystemPowerState::Waking;
        ESP_LOGI(kLogTag, "wake request");
        power_state_ = SystemPowerState::Running;
        break;
      case SystemMessage::SleepRequest:
        power_state_ = SystemPowerState::GoingToSleep;
        ESP_LOGI(kLogTag, "sleep request");
        power_state_ = SystemPowerState::Sleeping;
        break;
      case SystemMessage::SleepEntered:
        power_state_ = SystemPowerState::Sleeping;
        ESP_LOGI(kLogTag, "sleep entered");
        break;
      case SystemMessage::TouchInterruptDetected:
        if (power_state_ != SystemPowerState::Sleeping) {
          if (!app_display_notify_touch_interrupt(event.tick, event.value)) {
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
        twatch::bsp::PmuIrqStatus irq_status {};
        if (!twatch::bsp::pmu_read_irq_status(&irq_status)) {
          ESP_LOGW(kLogTag, "event received: PMU interrupt but status read failed");
          break;
        }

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
        if (!irq_status.button_pressed &&
            !irq_status.button_released &&
            !irq_status.button_short_press &&
            !irq_status.button_long_press) {
          ESP_LOGI(kLogTag,
                   "event received: PMU interrupt (unhandled), raw=0x%06lx gpio_level=%lu",
                   static_cast<unsigned long>(irq_status.raw),
                   static_cast<unsigned long>(event.value));
        }

        if (!twatch::bsp::pmu_clear_irq_status()) {
          ESP_LOGW(kLogTag, "event received: PMU interrupt but clear failed");
        }
        break;
      }
      case SystemMessage::MotionInterruptDetected:
        ESP_LOGI(kLogTag, "motion interrupt detected, level=%lu",
                 static_cast<unsigned long>(event.value));
        break;
      case SystemMessage::ButtonStateChanged:
      {
        const auto source = decode_button_source(event.value);
        const auto action = decode_button_action(event.value);
        ESP_LOGI(kLogTag,
                 "button action: source=%s action=%s power=%u foreground=%s",
                 button_source_name(source),
                 button_action_name(action),
                 static_cast<unsigned>(power_state_),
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
          case UiAction::PowerMenuCancel:
            return_to_watchface_from_foreground("power_menu_cancel");
            break;
          case UiAction::PowerMenuRestart:
            ESP_LOGI(kLogTag, "restart action placeholder requested from ui");
            break;
          case UiAction::PowerMenuPowerOff:
            ESP_LOGI(kLogTag, "power off action placeholder requested from ui");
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
