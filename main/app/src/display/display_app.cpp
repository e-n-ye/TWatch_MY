#include "display/display_app.h"

#include <cstdint>

#include <esp_heap_caps.h>
#include <esp_log.h>

#include "app_system_task.h"
#include "bsp_lcd.h"
#include "bsp_touch.h"
#include "display/gestures/edge_back_gesture.h"
#include "display/screens/power_menu_screen.h"
#include "display/screens/screen_off_screen.h"
#include "display/screens/settings_screen.h"
#include "display/screens/watchface_screen.h"

namespace {

using twatch::app::SystemEvent;
using twatch::app::encode_haptic_pattern;
using twatch::app::SystemMessage;
using twatch::app::encode_ui_action;

constexpr char kLogTag[] = "app_view";
constexpr uint32_t kQueueDepth = 12;
constexpr uint32_t kStackBytes = 7168;
constexpr UBaseType_t kPriority = 4;
constexpr uint32_t kTickPeriodMs = 2;
constexpr uint32_t kTaskDelayMinMs = 1;
constexpr uint32_t kTaskDelayMaxMs = 50;
constexpr uint32_t kDrawBufferLines = 40;
constexpr uint16_t kTouchRawMax = 240;

uint32_t clamp_delay_ms(uint32_t value) {
  if (value < kTaskDelayMinMs) {
    return kTaskDelayMinMs;
  }
  if (value > kTaskDelayMaxMs) {
    return kTaskDelayMaxMs;
  }
  return value;
}

int16_t clamp_touch_coord(uint16_t value, uint16_t max_value) {
  if (max_value == 0U) {
    return 0;
  }
  if (value >= max_value) {
    return static_cast<int16_t>(max_value - 1U);
  }
  return static_cast<int16_t>(value);
}

void map_touch_sample(const twatch::bsp::TouchSample& sample, lv_point_t* point) {
  if (point == nullptr) {
    return;
  }

  point->x = clamp_touch_coord(sample.x, kTouchRawMax);
  point->y = clamp_touch_coord(sample.y, kTouchRawMax);
}

const char* screen_name(twatch::app::display::ScreenId id) {
  switch (id) {
    case twatch::app::display::ScreenId::Watchface:
      return "watchface";
    case twatch::app::display::ScreenId::PowerMenu:
      return "power_menu";
    case twatch::app::display::ScreenId::Settings:
      return "settings";
    case twatch::app::display::ScreenId::ScreenOff:
      return "screen_off";
  }

  return "unknown";
}

}  // namespace

namespace twatch::app::display {

DisplayApp& display_app() {
  static DisplayApp instance;
  return instance;
}

bool DisplayApp::start() {
  if (queue_ == nullptr) {
    queue_ = xQueueCreate(kQueueDepth, sizeof(twatch::app::DisplayEvent));
    if (queue_ == nullptr) {
      ESP_LOGE(kLogTag, "failed to create display queue");
      return false;
    }
  }

  if (task_handle_ != nullptr) {
    return ready_;
  }

  startup_waiter_ = xTaskGetCurrentTaskHandle();
  const BaseType_t result = xTaskCreate(&DisplayApp::task_entry,
                                        "app_display",
                                        kStackBytes,
                                        this,
                                        kPriority,
                                        &task_handle_);
  if (result != pdPASS) {
    task_handle_ = nullptr;
    startup_waiter_ = nullptr;
    ESP_LOGE(kLogTag, "failed to create display task");
    return false;
  }

  (void) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
  return ready_;
}

bool DisplayApp::post(twatch::app::DisplayMessage message, const char* reason, uint32_t value) {
  const twatch::app::DisplayEvent event {
      message,
      reason,
      value,
      {},
      {},
  };
  return post(event);
}

bool DisplayApp::post(const twatch::app::DisplayEvent& event) {
  if (queue_ == nullptr) {
    return false;
  }

  if (xQueueSend(queue_, &event, 0) != pdTRUE) {
    ESP_LOGW(kLogTag, "drop display event: id=%u", static_cast<unsigned>(event.id));
    return false;
  }
  return true;
}

void DisplayApp::prepare_screen_load(lv_obj_t* root) {
  if (root == nullptr || display_ == nullptr) {
    return;
  }

  (void) twatch::bsp::lcd_fill_color(0x0000U);
  lv_screen_load(root);
  lv_obj_invalidate(root);
  lv_refr_now(display_);
}

bool DisplayApp::post_ui_action(twatch::app::UiAction action) {
  const SystemEvent event {
      SystemMessage::UiActionRequested,
      static_cast<uint32_t>(xTaskGetTickCount()),
      encode_ui_action(action),
  };
  return twatch::app::system_task().post(event, pdMS_TO_TICKS(10));
}

bool DisplayApp::post_haptic_request(twatch::app::HapticPattern pattern) {
  const SystemEvent event {
      SystemMessage::HapticRequested,
      static_cast<uint32_t>(xTaskGetTickCount()),
      encode_haptic_pattern(pattern),
  };
  return twatch::app::system_task().post(event, pdMS_TO_TICKS(10));
}

bool DisplayApp::post_rtc_set_request(uint16_t year,
                                      uint8_t month,
                                      uint8_t day,
                                      uint8_t hour,
                                      uint8_t minute) {
  const SystemEvent event {
      SystemMessage::RtcSetRequested,
      static_cast<uint32_t>(xTaskGetTickCount()),
      twatch::app::encode_rtc_set_request_value(year, month, day, hour, minute),
  };
  return twatch::app::system_task().post(event, pdMS_TO_TICKS(10));
}

void DisplayApp::task_entry(void* context) {
  auto* self = static_cast<DisplayApp*>(context);
  self->run();
}

void DisplayApp::lvgl_tick_cb(void*) {
  lv_tick_inc(kTickPeriodMs);
}

void DisplayApp::lvgl_flush_cb(lv_display_t*, const lv_area_t* area, uint8_t* px_map) {
  (void) twatch::bsp::lcd_draw_bitmap(area->x1, area->y1, area->x2 + 1, area->y2 + 1, px_map);
}

bool DisplayApp::on_lcd_flush_done(void* user_ctx) {
  auto* display = static_cast<lv_display_t*>(user_ctx);
  if (display == nullptr) {
    return false;
  }
  lv_display_flush_ready(display);
  return false;
}

void DisplayApp::lvgl_touch_read_cb(lv_indev_t* indev, lv_indev_data_t* data) {
  auto* self = static_cast<DisplayApp*>(lv_indev_get_user_data(indev));
  if (self == nullptr || data == nullptr) {
    return;
  }
  self->read_touch(data);
}

bool DisplayApp::init_runtime() {
  if (!twatch::bsp::lcd_init()) {
    ESP_LOGE(kLogTag, "lcd init failed");
    return false;
  }

  lv_init();

  const auto& lcd = twatch::bsp::lcd_config();
  draw_buffer_size_ = static_cast<size_t>(lcd.width) * kDrawBufferLines * sizeof(lv_color16_t);
  draw_buffer_1_ = heap_caps_malloc(draw_buffer_size_, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  draw_buffer_2_ = heap_caps_malloc(draw_buffer_size_, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (draw_buffer_1_ == nullptr) {
    ESP_LOGE(kLogTag, "failed to allocate primary LVGL draw buffer");
    return false;
  }
  if (draw_buffer_2_ == nullptr) {
    ESP_LOGW(kLogTag, "secondary LVGL draw buffer unavailable, fallback to single buffer");
  }

  display_ = lv_display_create(lcd.width, lcd.height);
  if (display_ == nullptr) {
    ESP_LOGE(kLogTag, "lv_display_create failed");
    return false;
  }

  lv_display_set_color_format(display_, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(display_,
                         draw_buffer_1_,
                         draw_buffer_2_,
                         draw_buffer_size_,
                         LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display_, &DisplayApp::lvgl_flush_cb);

  if (!twatch::bsp::lcd_register_flush_done_callback(&DisplayApp::on_lcd_flush_done, display_)) {
    ESP_LOGE(kLogTag, "failed to register LCD flush-done callback");
    return false;
  }

  touch_indev_ = lv_indev_create();
  if (touch_indev_ == nullptr) {
    ESP_LOGE(kLogTag, "lv_indev_create failed");
    return false;
  }
  lv_indev_set_type(touch_indev_, LV_INDEV_TYPE_POINTER);
  lv_indev_set_display(touch_indev_, display_);
  lv_indev_set_user_data(touch_indev_, this);
  lv_indev_set_read_cb(touch_indev_, &DisplayApp::lvgl_touch_read_cb);

  if (!register_screens()) {
    ESP_LOGE(kLogTag, "failed to create LVGL screens");
    return false;
  }

  esp_timer_create_args_t tick_args {};
  tick_args.callback = &DisplayApp::lvgl_tick_cb;
  tick_args.arg = this;
  tick_args.dispatch_method = ESP_TIMER_TASK;
  tick_args.name = "lvgl_tick";
  tick_args.skip_unhandled_events = false;
  if (esp_timer_create(&tick_args, &tick_timer_) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_timer_create failed");
    return false;
  }
  if (esp_timer_start_periodic(tick_timer_, kTickPeriodMs * 1000U) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_timer_start_periodic failed");
    return false;
  }

  touch_enabled_ = true;
  if (!screen_manager_.replace(ScreenId::Watchface, "display_init")) {
    ESP_LOGE(kLogTag, "failed to load initial watchface screen");
    return false;
  }
  ESP_LOGI(kLogTag,
           "display task ready: %ux%u buffer=%u bytes",
           static_cast<unsigned>(lcd.width),
           static_cast<unsigned>(lcd.height),
           static_cast<unsigned>(draw_buffer_size_));
  return true;
}

bool DisplayApp::register_screens() {
  if (!screen_manager_.register_screen(std::make_unique<WatchfaceScreen>(*this, *this)) ||
      !screen_manager_.register_screen(std::make_unique<PowerMenuScreen>(*this, *this)) ||
      !screen_manager_.register_screen(std::make_unique<SettingsScreen>(*this, *this)) ||
      !screen_manager_.register_screen(std::make_unique<ScreenOffScreen>(*this, *this))) {
    return false;
  }

  edge_back_gesture_ = std::make_unique<EdgeBackGesture>(*this);
  return edge_back_gesture_ != nullptr;
}

void DisplayApp::read_touch(lv_indev_data_t* data) {
  if (data == nullptr) {
    return;
  }

  if (!touch_enabled_ || !twatch::bsp::touch_is_ready()) {
    data->state = LV_INDEV_STATE_RELEASED;
    return;
  }

  const bool should_poll =
      touch_irq_pending_ || touch_tracking_active_ || twatch::bsp::touch_irq_is_asserted();
  if (!should_poll) {
    data->state = LV_INDEV_STATE_RELEASED;
    return;
  }

  twatch::bsp::TouchSample sample {};
  if (!twatch::bsp::touch_read_sample(&sample)) {
    data->state = LV_INDEV_STATE_RELEASED;
    touch_tracking_active_ = false;
    touch_irq_pending_ = false;
    if (edge_back_gesture_ != nullptr) {
      edge_back_gesture_->reset();
    }
    return;
  }

  Screen* current = screen_manager_.current_screen();
  if (sample.pressed) {
    lv_point_t point {};
    map_touch_sample(sample, &point);

    if (edge_back_gesture_ != nullptr &&
        edge_back_gesture_->handle(current, point, true, touch_tracking_active_)) {
      data->state = LV_INDEV_STATE_RELEASED;
      touch_tracking_active_ = true;
      touch_irq_pending_ = twatch::bsp::touch_irq_is_asserted();
      return;
    }

    data->state = LV_INDEV_STATE_PRESSED;
    data->point = point;
    touch_tracking_active_ = true;
    touch_irq_pending_ = twatch::bsp::touch_irq_is_asserted();
  } else {
    const lv_point_t last_point {0, 0};
    if (edge_back_gesture_ != nullptr &&
        edge_back_gesture_->handle(current, last_point, false, touch_tracking_active_)) {
      data->state = LV_INDEV_STATE_RELEASED;
      touch_tracking_active_ = false;
      touch_irq_pending_ = false;
      return;
    }

    data->state = LV_INDEV_STATE_RELEASED;
    touch_tracking_active_ = false;
    touch_irq_pending_ = false;
  }
}

void DisplayApp::handle_event(const twatch::app::DisplayEvent& event) {
  switch (event.id) {
    case twatch::app::DisplayMessage::ShowWatchface:
      touch_enabled_ = true;
      if (edge_back_gesture_ != nullptr) {
        edge_back_gesture_->reset();
      }
      (void) screen_manager_.replace(ScreenId::Watchface, event.reason);
      ESP_LOGI(kLogTag, "screen -> %s, reason=%s", screen_name(ScreenId::Watchface), event.reason != nullptr ? event.reason : "none");
      break;
    case twatch::app::DisplayMessage::ShowPowerMenu:
      touch_enabled_ = true;
      if (edge_back_gesture_ != nullptr) {
        edge_back_gesture_->reset();
      }
      (void) screen_manager_.replace(ScreenId::PowerMenu, event.reason);
      ESP_LOGI(kLogTag, "screen -> %s, reason=%s", screen_name(ScreenId::PowerMenu), event.reason != nullptr ? event.reason : "none");
      break;
    case twatch::app::DisplayMessage::ShowSettings:
      touch_enabled_ = true;
      if (edge_back_gesture_ != nullptr) {
        edge_back_gesture_->reset();
      }
      (void) screen_manager_.replace(ScreenId::Settings, event.reason);
      ESP_LOGI(kLogTag, "screen -> %s, reason=%s", screen_name(ScreenId::Settings), event.reason != nullptr ? event.reason : "none");
      break;
    case twatch::app::DisplayMessage::ShowScreenOff:
      touch_enabled_ = false;
      touch_irq_pending_ = false;
      touch_tracking_active_ = false;
      if (edge_back_gesture_ != nullptr) {
        edge_back_gesture_->reset();
      }
      (void) screen_manager_.replace(ScreenId::ScreenOff, event.reason);
      ESP_LOGI(kLogTag, "screen -> %s, reason=%s", screen_name(ScreenId::ScreenOff), event.reason != nullptr ? event.reason : "none");
      break;
    case twatch::app::DisplayMessage::TouchInterrupt:
      touch_irq_pending_ = event.value == 0;
      break;
    case twatch::app::DisplayMessage::UpdatePowerSummary:
    case twatch::app::DisplayMessage::UpdateTimeSummary:
    case twatch::app::DisplayMessage::RtcSetFailed:
      screen_manager_.handle_event(event);
      break;
  }
}

void DisplayApp::run() {
  ready_ = init_runtime();
  if (startup_waiter_ != nullptr) {
    xTaskNotifyGive(startup_waiter_);
    startup_waiter_ = nullptr;
  }

  if (!ready_) {
    ESP_LOGE(kLogTag, "display task initialization failed");
    vTaskDelete(nullptr);
    return;
  }

  uint32_t wait_ms = kTaskDelayMaxMs;
  while (true) {
    twatch::app::DisplayEvent event {};
    if (xQueueReceive(queue_, &event, pdMS_TO_TICKS(wait_ms)) == pdTRUE) {
      handle_event(event);
    }
    screen_manager_.update_current();
    wait_ms = clamp_delay_ms(lv_timer_handler());
  }
}

}  // namespace twatch::app::display
