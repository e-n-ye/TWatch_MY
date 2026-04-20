#include "app_display.h"

#include <cstdio>
#include <cstdint>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <lvgl.h>

#include "app_events.h"
#include "app_system_task.h"
#include "bsp_lcd.h"
#include "bsp_touch.h"
#include "calendar_utils.h"

namespace {

using twatch::app::SystemEvent;
using twatch::app::SystemMessage;
using twatch::app::UiAction;
using twatch::app::encode_ui_action;

constexpr char kLogTag[] = "app_view";
constexpr uint32_t kQueueDepth = 12;
constexpr uint32_t kStackBytes = 7168;
constexpr UBaseType_t kPriority = 4;
constexpr uint32_t kTickPeriodMs = 2;
constexpr uint32_t kTaskDelayMinMs = 1;
constexpr uint32_t kTaskDelayMaxMs = 50;
constexpr uint32_t kDrawBufferLines = 40;
constexpr int16_t kEdgeSwipeStartMaxX = 24;
constexpr int16_t kEdgeSwipeCommitDx = 56;
constexpr int16_t kEdgeSwipeCancelDx = -18;
constexpr int16_t kEdgeSwipeMaxDy = 120;
constexpr int16_t kEdgeSwipeVisualMaxDx = 84;
constexpr int16_t kEdgeSwipeVisualContentShift = 22;
constexpr int16_t kEdgeSwipeVisualHintWidth = 28;
constexpr int16_t kEdgeSwipeHintHeight = 172;
constexpr int16_t kEdgeSwipeHintTopOffset = 34;
constexpr uint16_t kTouchRawMax = 240;

enum class DisplayMessage : uint8_t {
  ShowWatchface,
  ShowPowerMenu,
  ShowSettings,
  ScreenOff,
  TouchInterrupt,
  UpdatePowerSummary,
  UpdateTimeSummary,
  RtcSetFailed,
};

enum class ScreenKind : uint8_t {
  Watchface = 0,
  PowerMenu = 1,
  Settings = 2,
  ScreenOff = 3,
};

enum class SettingsControlAction : uint8_t {
  PreviousField = 0,
  NextField = 1,
  DecrementField = 2,
  IncrementField = 3,
  Save = 4,
  Cancel = 5,
};

enum class EditableTimeField : uint8_t {
  Year = 0,
  Month = 1,
  Day = 2,
  Hour = 3,
  Minute = 4,
};

struct EditableTimeState {
  uint16_t year;
  uint8_t month;
  uint8_t day;
  uint8_t hour;
  uint8_t minute;
  EditableTimeField field;
  bool initialized;
};

struct DisplayEvent {
  DisplayMessage id;
  const char* reason;
  uint32_t value;
  twatch::app::DisplayPowerSummary power_summary;
  twatch::app::DisplayTimeSummary time_summary;
};

const char* editable_time_field_name(EditableTimeField field) {
  switch (field) {
    case EditableTimeField::Year:
      return "Year";
    case EditableTimeField::Month:
      return "Month";
    case EditableTimeField::Day:
      return "Day";
    case EditableTimeField::Hour:
      return "Hour";
    case EditableTimeField::Minute:
      return "Minute";
    default:
      return "Unknown";
  }
}

EditableTimeField previous_editable_field(EditableTimeField field) {
  switch (field) {
    case EditableTimeField::Year:
      return EditableTimeField::Minute;
    case EditableTimeField::Month:
      return EditableTimeField::Year;
    case EditableTimeField::Day:
      return EditableTimeField::Month;
    case EditableTimeField::Hour:
      return EditableTimeField::Day;
    case EditableTimeField::Minute:
      return EditableTimeField::Hour;
    default:
      return EditableTimeField::Year;
  }
}

EditableTimeField next_editable_field(EditableTimeField field) {
  switch (field) {
    case EditableTimeField::Year:
      return EditableTimeField::Month;
    case EditableTimeField::Month:
      return EditableTimeField::Day;
    case EditableTimeField::Day:
      return EditableTimeField::Hour;
    case EditableTimeField::Hour:
      return EditableTimeField::Minute;
    case EditableTimeField::Minute:
      return EditableTimeField::Year;
    default:
      return EditableTimeField::Year;
  }
}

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

  // Reference board library uses setRotation(2) and passes FT6X36 raw x/y through unchanged.
  point->x = clamp_touch_coord(sample.x, kTouchRawMax);
  point->y = clamp_touch_coord(sample.y, kTouchRawMax);
}

int16_t absolute_delta(int16_t value) {
  return value >= 0 ? value : static_cast<int16_t>(-value);
}

class DisplayTask {
 public:
  bool start();
  bool post(DisplayMessage message, const char* reason = nullptr, uint32_t value = 0);
  bool post(const DisplayEvent& event);

 private:
  static void task_entry(void* context);
  static void lvgl_tick_cb(void* context);
  static void lvgl_flush_cb(lv_display_t* display, const lv_area_t* area, uint8_t* px_map);
  static bool on_lcd_flush_done(void* user_ctx);
  static void lvgl_touch_read_cb(lv_indev_t* indev, lv_indev_data_t* data);
  static void power_menu_button_event_cb(lv_event_t* event);
  static void settings_button_event_cb(lv_event_t* event);

  bool init_runtime();
  bool create_screens();
  static void style_screen_black(lv_obj_t* screen);
  void update_edge_swipe_visuals(int16_t dx);
  void clear_edge_swipe_visuals();
  lv_obj_t* create_power_menu_button(lv_obj_t* parent,
                                     const char* text,
                                     UiAction action,
                                     uint32_t background_color);
  bool post_ui_action(UiAction action);
  bool post_rtc_set_request();
  bool is_edge_back_enabled() const;
  void reset_edge_swipe();
  bool try_handle_edge_swipe(const lv_point_t& point, bool pressed);
  void read_touch(lv_indev_data_t* data);
  void initialize_settings_time_from_summary();
  void normalize_settings_time();
  void adjust_settings_field(int delta);
  void update_settings_labels();
  void handle_settings_action(SettingsControlAction action);
  void update_watchface_time_labels();
  void update_watchface_power_labels();
  void render_watchface(const char* reason);
  void render_power_menu(const char* reason);
  void render_settings(const char* reason);
  void render_screen_off(const char* reason);
  void handle_event(const DisplayEvent& event);
  void run();

  QueueHandle_t queue_ = nullptr;
  TaskHandle_t task_handle_ = nullptr;
  TaskHandle_t startup_waiter_ = nullptr;
  lv_display_t* display_ = nullptr;
  lv_indev_t* touch_indev_ = nullptr;
  lv_obj_t* watchface_screen_ = nullptr;
  lv_obj_t* watchface_time_label_ = nullptr;
  lv_obj_t* watchface_subtitle_label_ = nullptr;
  lv_obj_t* watchface_power_label_ = nullptr;
  lv_obj_t* watchface_hint_label_ = nullptr;
  lv_obj_t* watchface_settings_button_ = nullptr;
  lv_obj_t* power_menu_screen_ = nullptr;
  lv_obj_t* power_menu_content_ = nullptr;
  lv_obj_t* power_menu_edge_hint_ = nullptr;
  lv_obj_t* power_menu_label_ = nullptr;
  lv_obj_t* power_menu_hint_label_ = nullptr;
  lv_obj_t* settings_screen_ = nullptr;
  lv_obj_t* settings_value_label_ = nullptr;
  lv_obj_t* settings_field_label_ = nullptr;
  lv_obj_t* settings_status_label_ = nullptr;
  esp_timer_handle_t tick_timer_ = nullptr;
  void* draw_buffer_1_ = nullptr;
  void* draw_buffer_2_ = nullptr;
  size_t draw_buffer_size_ = 0;
  bool ready_ = false;
  bool touch_enabled_ = false;
  bool touch_irq_pending_ = false;
  bool touch_tracking_active_ = false;
  bool power_summary_valid_ = false;
  twatch::app::DisplayPowerSummary power_summary_ {};
  bool time_summary_valid_ = false;
  twatch::app::DisplayTimeSummary time_summary_ {};
  EditableTimeState settings_time_ {2026U, 1U, 1U, 0U, 0U, EditableTimeField::Year, false};
  ScreenKind current_screen_ = ScreenKind::Watchface;
  bool edge_swipe_candidate_ = false;
  bool edge_swipe_triggered_ = false;
  bool edge_swipe_commit_ready_ = false;
  lv_point_t edge_swipe_start_ {0, 0};
  lv_point_t edge_swipe_last_point_ {0, 0};
};

DisplayTask& display_task() {
  static DisplayTask instance;
  return instance;
}

bool DisplayTask::start() {
  if (queue_ == nullptr) {
    queue_ = xQueueCreate(kQueueDepth, sizeof(DisplayEvent));
    if (queue_ == nullptr) {
      ESP_LOGE(kLogTag, "failed to create display queue");
      return false;
    }
  }

  if (task_handle_ != nullptr) {
    return ready_;
  }

  startup_waiter_ = xTaskGetCurrentTaskHandle();
  const BaseType_t result = xTaskCreate(&DisplayTask::task_entry,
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

bool DisplayTask::post(DisplayMessage message, const char* reason, uint32_t value) {
  const DisplayEvent event {
      message,
      reason,
      value,
      {},
      {},
  };
  return post(event);
}

bool DisplayTask::post(const DisplayEvent& event) {
  if (queue_ == nullptr) {
    return false;
  }

  if (xQueueSend(queue_, &event, 0) != pdTRUE) {
    ESP_LOGW(kLogTag, "drop display event: id=%u", static_cast<unsigned>(event.id));
    return false;
  }
  return true;
}

void DisplayTask::task_entry(void* context) {
  auto* self = static_cast<DisplayTask*>(context);
  self->run();
}

void DisplayTask::lvgl_tick_cb(void*) {
  lv_tick_inc(kTickPeriodMs);
}

void DisplayTask::lvgl_flush_cb(lv_display_t*, const lv_area_t* area, uint8_t* px_map) {
  (void) twatch::bsp::lcd_draw_bitmap(area->x1,
                                      area->y1,
                                      area->x2 + 1,
                                      area->y2 + 1,
                                      px_map);
}

bool DisplayTask::on_lcd_flush_done(void* user_ctx) {
  auto* display = static_cast<lv_display_t*>(user_ctx);
  if (display == nullptr) {
    return false;
  }
  lv_display_flush_ready(display);
  return false;
}

void DisplayTask::lvgl_touch_read_cb(lv_indev_t* indev, lv_indev_data_t* data) {
  auto* self = static_cast<DisplayTask*>(lv_indev_get_user_data(indev));
  if (self == nullptr || data == nullptr) {
    return;
  }
  self->read_touch(data);
}

void DisplayTask::power_menu_button_event_cb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }

  auto* self = static_cast<DisplayTask*>(lv_event_get_user_data(event));
  if (self == nullptr) {
    return;
  }

  lv_obj_t* button = lv_event_get_target_obj(event);
  if (button == nullptr) {
    return;
  }

  const auto action = static_cast<UiAction>(
      reinterpret_cast<uintptr_t>(lv_obj_get_user_data(button)));
  if (!self->post_ui_action(action)) {
    ESP_LOGW(kLogTag, "failed to post ui action: action=%u", static_cast<unsigned>(action));
  }
}

void DisplayTask::settings_button_event_cb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }

  auto* self = static_cast<DisplayTask*>(lv_event_get_user_data(event));
  if (self == nullptr) {
    return;
  }

  lv_obj_t* button = lv_event_get_target_obj(event);
  if (button == nullptr) {
    return;
  }

  const auto action = static_cast<SettingsControlAction>(
      reinterpret_cast<uintptr_t>(lv_obj_get_user_data(button)));
  self->handle_settings_action(action);
}

bool DisplayTask::init_runtime() {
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
  lv_display_set_flush_cb(display_, &DisplayTask::lvgl_flush_cb);

  if (!twatch::bsp::lcd_register_flush_done_callback(&DisplayTask::on_lcd_flush_done, display_)) {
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
  lv_indev_set_read_cb(touch_indev_, &DisplayTask::lvgl_touch_read_cb);

  if (!create_screens()) {
    ESP_LOGE(kLogTag, "failed to create LVGL screens");
    return false;
  }

  esp_timer_create_args_t tick_args {};
  tick_args.callback = &DisplayTask::lvgl_tick_cb;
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

  render_watchface("display_init");
  ESP_LOGI(kLogTag,
           "display task ready: %ux%u buffer=%u bytes",
           static_cast<unsigned>(lcd.width),
           static_cast<unsigned>(lcd.height),
           static_cast<unsigned>(draw_buffer_size_));
  return true;
}

bool DisplayTask::create_screens() {
  const auto& lcd = twatch::bsp::lcd_config();

  watchface_screen_ = lv_obj_create(nullptr);
  power_menu_screen_ = lv_obj_create(nullptr);
  if (watchface_screen_ == nullptr || power_menu_screen_ == nullptr) {
    return false;
  }

  style_screen_black(watchface_screen_);
  style_screen_black(power_menu_screen_);
  lv_obj_set_size(watchface_screen_, lcd.width, lcd.height);
  lv_obj_set_size(power_menu_screen_, lcd.width, lcd.height);
  lv_obj_remove_flag(watchface_screen_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(power_menu_screen_, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* watchface_card = lv_obj_create(watchface_screen_);
  lv_obj_set_size(watchface_card, 204, 156);
  lv_obj_center(watchface_card);
  lv_obj_remove_flag(watchface_card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(watchface_card, lv_color_hex(0x111111), 0);
  lv_obj_set_style_bg_opa(watchface_card, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(watchface_card, 1, 0);
  lv_obj_set_style_border_color(watchface_card, lv_color_hex(0x2E2E2E), 0);
  lv_obj_set_style_radius(watchface_card, 18, 0);
  lv_obj_set_style_pad_all(watchface_card, 16, 0);

  watchface_time_label_ = lv_label_create(watchface_card);
  watchface_subtitle_label_ = lv_label_create(watchface_card);
  watchface_power_label_ = lv_label_create(watchface_card);
  watchface_settings_button_ = lv_button_create(watchface_card);
  watchface_hint_label_ = lv_label_create(watchface_screen_);
  if (watchface_time_label_ == nullptr ||
      watchface_subtitle_label_ == nullptr ||
      watchface_power_label_ == nullptr ||
      watchface_settings_button_ == nullptr ||
      watchface_hint_label_ == nullptr) {
    return false;
  }

  lv_label_set_text(watchface_time_label_, "--:--:--");
  lv_obj_set_style_text_font(watchface_time_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(watchface_time_label_, lv_color_hex(0xF5F5F5), 0);
  lv_obj_align(watchface_time_label_, LV_ALIGN_TOP_LEFT, 0, 0);

  lv_label_set_text(watchface_subtitle_label_, "Waiting for RTC time");
  lv_obj_set_style_text_font(watchface_subtitle_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(watchface_subtitle_label_, lv_color_hex(0xB0B0B0), 0);
  lv_obj_align_to(watchface_subtitle_label_, watchface_time_label_, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);

  lv_label_set_text(watchface_power_label_, "Power status unknown");
  lv_obj_set_style_text_font(watchface_power_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(watchface_power_label_, lv_color_hex(0x8FD1C7), 0);
  lv_obj_set_width(watchface_power_label_, 170);
  lv_label_set_long_mode(watchface_power_label_, LV_LABEL_LONG_WRAP);
  lv_obj_align_to(watchface_power_label_, watchface_subtitle_label_, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);

  lv_obj_set_size(watchface_settings_button_, 110, 30);
  lv_obj_set_style_bg_color(watchface_settings_button_, lv_color_hex(0x1F3C5A), 0);
  lv_obj_set_style_bg_opa(watchface_settings_button_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(watchface_settings_button_, 0, 0);
  lv_obj_set_style_radius(watchface_settings_button_, 10, 0);
  lv_obj_add_event_cb(watchface_settings_button_,
                      &DisplayTask::power_menu_button_event_cb,
                      LV_EVENT_CLICKED,
                      this);
  lv_obj_set_user_data(watchface_settings_button_,
                       reinterpret_cast<void*>(static_cast<uintptr_t>(UiAction::OpenSettings)));
  lv_obj_align_to(watchface_settings_button_, watchface_power_label_, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 12);

  lv_obj_t* watchface_settings_label = lv_label_create(watchface_settings_button_);
  if (watchface_settings_label == nullptr) {
    return false;
  }
  lv_label_set_text(watchface_settings_label, "Settings");
  lv_obj_set_style_text_font(watchface_settings_label, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(watchface_settings_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_center(watchface_settings_label);

  lv_label_set_text(watchface_hint_label_, "Long press side button for menu");
  lv_obj_set_style_text_font(watchface_hint_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(watchface_hint_label_, lv_color_hex(0x707070), 0);
  lv_obj_align(watchface_hint_label_, LV_ALIGN_BOTTOM_MID, 0, -18);

  power_menu_content_ = lv_obj_create(power_menu_screen_);
  power_menu_edge_hint_ = lv_obj_create(power_menu_screen_);
  if (power_menu_content_ == nullptr || power_menu_edge_hint_ == nullptr) {
    return false;
  }

  lv_obj_set_size(power_menu_content_, lcd.width, lcd.height);
  lv_obj_align(power_menu_content_, LV_ALIGN_TOP_LEFT, 0, 0);
  lv_obj_remove_flag(power_menu_content_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_opa(power_menu_content_, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(power_menu_content_, 0, 0);
  lv_obj_set_style_pad_all(power_menu_content_, 0, 0);

  lv_obj_set_size(power_menu_edge_hint_, 0, kEdgeSwipeHintHeight);
  lv_obj_align(power_menu_edge_hint_, LV_ALIGN_TOP_LEFT, 0, kEdgeSwipeHintTopOffset);
  lv_obj_remove_flag(power_menu_edge_hint_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(power_menu_edge_hint_, lv_color_hex(0xD8E6FF), 0);
  lv_obj_set_style_bg_opa(power_menu_edge_hint_, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(power_menu_edge_hint_, 0, 0);
  lv_obj_set_style_radius(power_menu_edge_hint_, LV_RADIUS_CIRCLE, 0);
  lv_obj_move_foreground(power_menu_edge_hint_);

  power_menu_label_ = lv_label_create(power_menu_content_);
  power_menu_hint_label_ = lv_label_create(power_menu_content_);
  if (power_menu_label_ == nullptr || power_menu_hint_label_ == nullptr) {
    return false;
  }

  lv_label_set_text(power_menu_label_, "Power Menu");
  lv_obj_set_style_text_font(power_menu_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(power_menu_label_, lv_color_hex(0xF5F5F5), 0);
  lv_obj_align(power_menu_label_, LV_ALIGN_TOP_MID, 0, 28);

  lv_label_set_text(power_menu_hint_label_, "Touch a button to continue");
  lv_obj_set_style_text_font(power_menu_hint_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(power_menu_hint_label_, lv_color_hex(0x8C8C8C), 0);
  lv_obj_align_to(power_menu_hint_label_, power_menu_label_, LV_ALIGN_OUT_BOTTOM_MID, 0, 8);

  lv_obj_t* button_column = lv_obj_create(power_menu_content_);
  if (button_column == nullptr) {
    return false;
  }
  lv_obj_set_size(button_column, 190, 126);
  lv_obj_align(button_column, LV_ALIGN_CENTER, 0, 26);
  lv_obj_remove_flag(button_column, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(button_column, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_bg_opa(button_column, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(button_column, 0, 0);
  lv_obj_set_style_pad_all(button_column, 0, 0);
  lv_obj_set_style_pad_gap(button_column, 10, 0);

  if (create_power_menu_button(button_column, "Power Off", UiAction::PowerMenuPowerOff, 0x6F1D1B) == nullptr ||
      create_power_menu_button(button_column, "Restart", UiAction::PowerMenuRestart, 0x5A401A) == nullptr ||
      create_power_menu_button(button_column, "Cancel", UiAction::PowerMenuCancel, 0x1F3C5A) == nullptr) {
    return false;
  }

  settings_screen_ = lv_obj_create(nullptr);
  if (settings_screen_ == nullptr) {
    return false;
  }
  style_screen_black(settings_screen_);
  lv_obj_set_size(settings_screen_, lcd.width, lcd.height);
  lv_obj_remove_flag(settings_screen_, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* settings_card = lv_obj_create(settings_screen_);
  if (settings_card == nullptr) {
    return false;
  }
  lv_obj_set_size(settings_card, 212, 184);
  lv_obj_center(settings_card);
  lv_obj_remove_flag(settings_card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(settings_card, lv_color_hex(0x101010), 0);
  lv_obj_set_style_bg_opa(settings_card, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(settings_card, 1, 0);
  lv_obj_set_style_border_color(settings_card, lv_color_hex(0x2E2E2E), 0);
  lv_obj_set_style_radius(settings_card, 18, 0);
  lv_obj_set_style_pad_all(settings_card, 14, 0);

  lv_obj_t* settings_title = lv_label_create(settings_card);
  settings_value_label_ = lv_label_create(settings_card);
  settings_field_label_ = lv_label_create(settings_card);
  settings_status_label_ = lv_label_create(settings_card);
  if (settings_title == nullptr ||
      settings_value_label_ == nullptr ||
      settings_field_label_ == nullptr ||
      settings_status_label_ == nullptr) {
    return false;
  }

  lv_label_set_text(settings_title, "Settings / Time");
  lv_obj_set_style_text_font(settings_title, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(settings_title, lv_color_hex(0xF5F5F5), 0);
  lv_obj_align(settings_title, LV_ALIGN_TOP_MID, 0, 0);

  lv_label_set_text(settings_value_label_, "2026-01-01 00:00");
  lv_obj_set_style_text_font(settings_value_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(settings_value_label_, lv_color_hex(0xD9E4FF), 0);
  lv_obj_align_to(settings_value_label_, settings_title, LV_ALIGN_OUT_BOTTOM_MID, 0, 14);

  lv_label_set_text(settings_field_label_, "Editing: Year");
  lv_obj_set_style_text_font(settings_field_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(settings_field_label_, lv_color_hex(0x9AA4B5), 0);
  lv_obj_align_to(settings_field_label_, settings_value_label_, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);

  lv_label_set_text(settings_status_label_, "Adjust fields, then save");
  lv_obj_set_style_text_font(settings_status_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(settings_status_label_, lv_color_hex(0x7BA7C7), 0);
  lv_obj_align(settings_status_label_, LV_ALIGN_BOTTOM_MID, 0, -6);

  lv_obj_t* settings_button_grid = lv_obj_create(settings_card);
  if (settings_button_grid == nullptr) {
    return false;
  }
  lv_obj_set_size(settings_button_grid, 180, 88);
  lv_obj_align(settings_button_grid, LV_ALIGN_CENTER, 0, 26);
  lv_obj_remove_flag(settings_button_grid, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_opa(settings_button_grid, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(settings_button_grid, 0, 0);
  lv_obj_set_style_pad_all(settings_button_grid, 0, 0);
  lv_obj_set_style_pad_gap(settings_button_grid, 8, 0);
  lv_obj_set_flex_flow(settings_button_grid, LV_FLEX_FLOW_ROW_WRAP);

  const struct {
    const char* text;
    SettingsControlAction action;
    uint32_t color;
  } settings_buttons[] = {
      {"Prev", SettingsControlAction::PreviousField, 0x334155},
      {"Next", SettingsControlAction::NextField, 0x334155},
      {"-", SettingsControlAction::DecrementField, 0x4B5563},
      {"+", SettingsControlAction::IncrementField, 0x4B5563},
      {"Save", SettingsControlAction::Save, 0x14532D},
      {"Cancel", SettingsControlAction::Cancel, 0x6F1D1B},
  };

  for (const auto& button_spec : settings_buttons) {
    lv_obj_t* button = lv_button_create(settings_button_grid);
    if (button == nullptr) {
      return false;
    }
    lv_obj_set_size(button, 86, 24);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(button, lv_color_hex(button_spec.color), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_radius(button, 10, 0);
    lv_obj_add_event_cb(button,
                        &DisplayTask::settings_button_event_cb,
                        LV_EVENT_CLICKED,
                        this);
    lv_obj_set_user_data(button,
                         reinterpret_cast<void*>(static_cast<uintptr_t>(button_spec.action)));

    lv_obj_t* label = lv_label_create(button);
    if (label == nullptr) {
      return false;
    }
    lv_label_set_text(label, button_spec.text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(label);
  }

  return true;
}

void DisplayTask::update_watchface_time_labels() {
  if (watchface_time_label_ == nullptr || watchface_subtitle_label_ == nullptr) {
    return;
  }

  if (!time_summary_valid_ || !time_summary_.valid) {
    lv_label_set_text(watchface_time_label_, "--:--:--");
    lv_label_set_text(watchface_subtitle_label_, "Waiting for RTC time");
    return;
  }

  char time_buffer[16] = {};
  char date_buffer[24] = {};
  std::snprintf(time_buffer,
                sizeof(time_buffer),
                "%02u:%02u:%02u",
                static_cast<unsigned>(time_summary_.hour),
                static_cast<unsigned>(time_summary_.minute),
                static_cast<unsigned>(time_summary_.second));
  std::snprintf(date_buffer,
                sizeof(date_buffer),
                "%04u-%02u-%02u",
                static_cast<unsigned>(time_summary_.year),
                static_cast<unsigned>(time_summary_.month),
                static_cast<unsigned>(time_summary_.day));
  lv_label_set_text(watchface_time_label_, time_buffer);
  lv_label_set_text(watchface_subtitle_label_, date_buffer);
}

void DisplayTask::update_watchface_power_labels() {
  if (watchface_power_label_ == nullptr) {
    return;
  }

  if (!power_summary_valid_) {
    lv_label_set_text(watchface_power_label_, "Power status unknown");
    ESP_LOGI(kLogTag, "watchface power text -> Power status unknown");
    return;
  }

  char buffer[96] = {};
  if (!power_summary_.battery_present) {
    if (power_summary_.external_power_present) {
      std::snprintf(buffer, sizeof(buffer), "USB power | no battery");
    } else {
      std::snprintf(buffer, sizeof(buffer), "Battery disconnected");
    }
  } else if (power_summary_.external_power_present) {
    const char* power_text = power_summary_.charging ? "Charging" : "External power";
    std::snprintf(buffer, sizeof(buffer), "%s", power_text);
  } else if (power_summary_.battery_percent >= 0) {
    std::snprintf(buffer,
                  sizeof(buffer),
                  "Battery power | %d%%",
                  static_cast<int>(power_summary_.battery_percent));
  } else {
    std::snprintf(buffer, sizeof(buffer), "Battery power");
  }

  lv_label_set_text(watchface_power_label_, buffer);
  ESP_LOGI(kLogTag,
           "watchface power text -> %s [battery=%u external=%u charging=%u done=%u pct=%d]",
           buffer,
           static_cast<unsigned>(power_summary_.battery_present),
           static_cast<unsigned>(power_summary_.external_power_present),
           static_cast<unsigned>(power_summary_.charging),
           static_cast<unsigned>(power_summary_.charge_done),
           static_cast<int>(power_summary_.battery_percent));
}

void DisplayTask::style_screen_black(lv_obj_t* screen) {
  if (screen == nullptr) {
    return;
  }

  lv_obj_remove_style_all(screen);
  lv_obj_set_size(screen, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_bg_color(screen, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(screen, 0, 0);
  lv_obj_set_style_pad_all(screen, 0, 0);
}

void DisplayTask::update_edge_swipe_visuals(int16_t dx) {
  if (power_menu_content_ == nullptr || power_menu_edge_hint_ == nullptr) {
    return;
  }

  if (dx < 0) {
    dx = 0;
  }
  if (dx > kEdgeSwipeVisualMaxDx) {
    dx = kEdgeSwipeVisualMaxDx;
  }

  const int16_t content_shift =
      static_cast<int16_t>((dx * kEdgeSwipeVisualContentShift) / kEdgeSwipeVisualMaxDx);
  const int16_t hint_width =
      static_cast<int16_t>((dx * kEdgeSwipeVisualHintWidth) / kEdgeSwipeVisualMaxDx);
  const lv_opa_t hint_opa = static_cast<lv_opa_t>((dx * LV_OPA_60) / kEdgeSwipeVisualMaxDx);

  lv_obj_set_style_translate_x(power_menu_content_, content_shift, 0);
  lv_obj_set_width(power_menu_edge_hint_, hint_width);
  lv_obj_set_style_bg_opa(power_menu_edge_hint_, hint_opa, 0);
}

void DisplayTask::clear_edge_swipe_visuals() {
  if (power_menu_content_ == nullptr || power_menu_edge_hint_ == nullptr) {
    return;
  }

  lv_obj_set_style_translate_x(power_menu_content_, 0, 0);
  lv_obj_set_width(power_menu_edge_hint_, 0);
  lv_obj_set_style_bg_opa(power_menu_edge_hint_, LV_OPA_TRANSP, 0);
}

lv_obj_t* DisplayTask::create_power_menu_button(lv_obj_t* parent,
                                                const char* text,
                                                UiAction action,
                                                uint32_t background_color) {
  lv_obj_t* button = lv_button_create(parent);
  if (button == nullptr) {
    return nullptr;
  }

  lv_obj_set_size(button, 190, 34);
  lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(button, lv_color_hex(background_color), 0);
  lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(button, 0, 0);
  lv_obj_set_style_radius(button, 10, 0);
  lv_obj_add_event_cb(button,
                      &DisplayTask::power_menu_button_event_cb,
                      LV_EVENT_CLICKED,
                      this);
  lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<uintptr_t>(action)));

  lv_obj_t* label = lv_label_create(button);
  if (label == nullptr) {
    return nullptr;
  }
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_center(label);
  return button;
}

bool DisplayTask::post_ui_action(UiAction action) {
  const SystemEvent event {
      SystemMessage::UiActionRequested,
      static_cast<uint32_t>(xTaskGetTickCount()),
      encode_ui_action(action),
  };
  return twatch::app::system_task().post(event, pdMS_TO_TICKS(10));
}

bool DisplayTask::post_rtc_set_request() {
  const SystemEvent event {
      SystemMessage::RtcSetRequested,
      static_cast<uint32_t>(xTaskGetTickCount()),
      twatch::app::encode_rtc_set_request_value(settings_time_.year,
                                                settings_time_.month,
                                                settings_time_.day,
                                                settings_time_.hour,
                                                settings_time_.minute),
  };
  return twatch::app::system_task().post(event, pdMS_TO_TICKS(10));
}

bool DisplayTask::is_edge_back_enabled() const {
  return current_screen_ == ScreenKind::PowerMenu || current_screen_ == ScreenKind::Settings;
}

void DisplayTask::initialize_settings_time_from_summary() {
  settings_time_.field = EditableTimeField::Year;
  settings_time_.initialized = true;

  if (time_summary_valid_ && time_summary_.valid) {
    settings_time_.year = time_summary_.year;
    settings_time_.month = time_summary_.month;
    settings_time_.day = time_summary_.day;
    settings_time_.hour = time_summary_.hour;
    settings_time_.minute = time_summary_.minute;
  } else {
    settings_time_.year = twatch::app::kRtcSetYearBase;
    settings_time_.month = 1U;
    settings_time_.day = 1U;
    settings_time_.hour = 0U;
    settings_time_.minute = 0U;
  }

  normalize_settings_time();
}

void DisplayTask::normalize_settings_time() {
  if (settings_time_.year < twatch::app::kRtcSetYearBase) {
    settings_time_.year = twatch::app::kRtcSetYearBase;
  } else if (settings_time_.year > twatch::app::kRtcSetYearMax) {
    settings_time_.year = twatch::app::kRtcSetYearMax;
  }

  if (settings_time_.month < 1U) {
    settings_time_.month = 12U;
  } else if (settings_time_.month > 12U) {
    settings_time_.month = 1U;
  }

  const uint8_t max_day = twatch::utils::days_in_month(settings_time_.year, settings_time_.month);
  if (settings_time_.day < 1U) {
    settings_time_.day = max_day;
  } else if (settings_time_.day > max_day) {
    settings_time_.day = max_day;
  }

  if (settings_time_.hour > 23U) {
    settings_time_.hour = 0U;
  }
  if (settings_time_.minute > 59U) {
    settings_time_.minute = 0U;
  }
}

void DisplayTask::adjust_settings_field(int delta) {
  switch (settings_time_.field) {
    case EditableTimeField::Year:
      if (delta > 0) {
        settings_time_.year =
            settings_time_.year >= twatch::app::kRtcSetYearMax ? twatch::app::kRtcSetYearBase
                                                               : static_cast<uint16_t>(settings_time_.year + 1U);
      } else {
        settings_time_.year =
            settings_time_.year <= twatch::app::kRtcSetYearBase ? twatch::app::kRtcSetYearMax
                                                                : static_cast<uint16_t>(settings_time_.year - 1U);
      }
      break;
    case EditableTimeField::Month:
      if (delta > 0) {
        settings_time_.month = settings_time_.month >= 12U ? 1U : static_cast<uint8_t>(settings_time_.month + 1U);
      } else {
        settings_time_.month = settings_time_.month <= 1U ? 12U : static_cast<uint8_t>(settings_time_.month - 1U);
      }
      break;
    case EditableTimeField::Day:
    {
      const uint8_t max_day = twatch::utils::days_in_month(settings_time_.year, settings_time_.month);
      if (delta > 0) {
        settings_time_.day = settings_time_.day >= max_day ? 1U : static_cast<uint8_t>(settings_time_.day + 1U);
      } else {
        settings_time_.day = settings_time_.day <= 1U ? max_day : static_cast<uint8_t>(settings_time_.day - 1U);
      }
      break;
    }
    case EditableTimeField::Hour:
      if (delta > 0) {
        settings_time_.hour = settings_time_.hour >= 23U ? 0U : static_cast<uint8_t>(settings_time_.hour + 1U);
      } else {
        settings_time_.hour = settings_time_.hour == 0U ? 23U : static_cast<uint8_t>(settings_time_.hour - 1U);
      }
      break;
    case EditableTimeField::Minute:
      if (delta > 0) {
        settings_time_.minute = settings_time_.minute >= 59U ? 0U : static_cast<uint8_t>(settings_time_.minute + 1U);
      } else {
        settings_time_.minute =
            settings_time_.minute == 0U ? 59U : static_cast<uint8_t>(settings_time_.minute - 1U);
      }
      break;
  }

  normalize_settings_time();
}

void DisplayTask::update_settings_labels() {
  if (settings_value_label_ == nullptr || settings_field_label_ == nullptr || settings_status_label_ == nullptr) {
    return;
  }

  char value_buffer[32] = {};
  char field_buffer[32] = {};
  std::snprintf(value_buffer,
                sizeof(value_buffer),
                "%04u-%02u-%02u %02u:%02u",
                static_cast<unsigned>(settings_time_.year),
                static_cast<unsigned>(settings_time_.month),
                static_cast<unsigned>(settings_time_.day),
                static_cast<unsigned>(settings_time_.hour),
                static_cast<unsigned>(settings_time_.minute));
  std::snprintf(field_buffer,
                sizeof(field_buffer),
                "Editing: %s",
                editable_time_field_name(settings_time_.field));
  lv_label_set_text(settings_value_label_, value_buffer);
  lv_label_set_text(settings_field_label_, field_buffer);
}

void DisplayTask::handle_settings_action(SettingsControlAction action) {
  if (!settings_time_.initialized) {
    initialize_settings_time_from_summary();
  }

  switch (action) {
    case SettingsControlAction::PreviousField:
      settings_time_.field = previous_editable_field(settings_time_.field);
      lv_label_set_text(settings_status_label_, "Field changed");
      break;
    case SettingsControlAction::NextField:
      settings_time_.field = next_editable_field(settings_time_.field);
      lv_label_set_text(settings_status_label_, "Field changed");
      break;
    case SettingsControlAction::DecrementField:
      adjust_settings_field(-1);
      lv_label_set_text(settings_status_label_, "Value updated");
      break;
    case SettingsControlAction::IncrementField:
      adjust_settings_field(1);
      lv_label_set_text(settings_status_label_, "Value updated");
      break;
    case SettingsControlAction::Save:
      if (!post_rtc_set_request()) {
        lv_label_set_text(settings_status_label_, "Save queue failed");
        ESP_LOGW(kLogTag, "failed to enqueue rtc set request");
        return;
      }
      lv_label_set_text(settings_status_label_, "Saving...");
      break;
    case SettingsControlAction::Cancel:
      if (!post_ui_action(UiAction::NavigateBack)) {
        ESP_LOGW(kLogTag, "failed to post ui action: action=%u",
                 static_cast<unsigned>(UiAction::NavigateBack));
      }
      return;
  }

  update_settings_labels();
}

void DisplayTask::reset_edge_swipe() {
  edge_swipe_candidate_ = false;
  edge_swipe_triggered_ = false;
  edge_swipe_commit_ready_ = false;
  edge_swipe_start_.x = 0;
  edge_swipe_start_.y = 0;
  edge_swipe_last_point_.x = 0;
  edge_swipe_last_point_.y = 0;
  clear_edge_swipe_visuals();
}

bool DisplayTask::try_handle_edge_swipe(const lv_point_t& point, bool pressed) {
  if (!is_edge_back_enabled()) {
    reset_edge_swipe();
    return false;
  }

  if (!touch_tracking_active_) {
    reset_edge_swipe();
    if (pressed && point.x <= kEdgeSwipeStartMaxX) {
      edge_swipe_candidate_ = true;
      edge_swipe_start_ = point;
      edge_swipe_last_point_ = point;
    }
  }

  if (!pressed) {
    const bool consumed = edge_swipe_candidate_ || edge_swipe_triggered_ || edge_swipe_commit_ready_;
    const bool should_commit = edge_swipe_commit_ready_;
    const lv_point_t start_point = edge_swipe_start_;
    const lv_point_t last_point = edge_swipe_last_point_;
    const int16_t dx = static_cast<int16_t>(last_point.x - edge_swipe_start_.x);
    const int16_t dy = absolute_delta(static_cast<int16_t>(last_point.y - edge_swipe_start_.y));
    reset_edge_swipe();

    if (should_commit) {
      if (!post_ui_action(UiAction::NavigateBack)) {
        ESP_LOGW(kLogTag, "failed to post ui action: action=%u",
                 static_cast<unsigned>(UiAction::NavigateBack));
      } else {
        ESP_LOGI(kLogTag,
                 "edge swipe back commit: start=(%d,%d) end=(%d,%d) dx=%d dy=%d",
                 start_point.x,
                 start_point.y,
                 last_point.x,
                 last_point.y,
                 dx,
                 dy);
      }
    }

    return consumed;
  }

  if (!edge_swipe_candidate_) {
    return false;
  }

  edge_swipe_last_point_ = point;
  const int16_t dx = static_cast<int16_t>(point.x - edge_swipe_start_.x);
  const int16_t dy = absolute_delta(static_cast<int16_t>(point.y - edge_swipe_start_.y));

  if (dx <= kEdgeSwipeCancelDx) {
    reset_edge_swipe();
    return true;
  }

  edge_swipe_commit_ready_ =
      dx >= kEdgeSwipeCommitDx &&
      dy <= kEdgeSwipeMaxDy &&
      (dx * 2) >= dy;
  edge_swipe_triggered_ = edge_swipe_commit_ready_;
  update_edge_swipe_visuals(dx);

  return true;
}

void DisplayTask::read_touch(lv_indev_data_t* data) {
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
    return;
  }

  if (sample.pressed) {
    lv_point_t point {};
    map_touch_sample(sample, &point);

    if (try_handle_edge_swipe(point, true)) {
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
    if (try_handle_edge_swipe(last_point, false)) {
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

void DisplayTask::render_watchface(const char* reason) {
  touch_enabled_ = true;
  current_screen_ = ScreenKind::Watchface;
  reset_edge_swipe();
  update_watchface_time_labels();
  update_watchface_power_labels();
  (void) twatch::bsp::lcd_fill_color(0x0000U);
  if (watchface_screen_ != nullptr) {
    lv_screen_load(watchface_screen_);
    lv_obj_invalidate(watchface_screen_);
    lv_refr_now(display_);
  }
  ESP_LOGI(kLogTag, "screen -> watchface, reason=%s", reason != nullptr ? reason : "none");
}

void DisplayTask::render_power_menu(const char* reason) {
  touch_enabled_ = true;
  current_screen_ = ScreenKind::PowerMenu;
  reset_edge_swipe();
  (void) twatch::bsp::lcd_fill_color(0x0000U);
  if (power_menu_screen_ != nullptr) {
    lv_screen_load(power_menu_screen_);
    lv_obj_invalidate(power_menu_screen_);
    lv_refr_now(display_);
  }
  ESP_LOGI(kLogTag, "screen -> power_menu, reason=%s", reason != nullptr ? reason : "none");
}

void DisplayTask::render_settings(const char* reason) {
  touch_enabled_ = true;
  current_screen_ = ScreenKind::Settings;
  reset_edge_swipe();
  initialize_settings_time_from_summary();
  update_settings_labels();
  if (settings_status_label_ != nullptr) {
    lv_label_set_text(settings_status_label_, "Adjust fields, then save");
  }
  (void) twatch::bsp::lcd_fill_color(0x0000U);
  if (settings_screen_ != nullptr) {
    lv_screen_load(settings_screen_);
    lv_obj_invalidate(settings_screen_);
    lv_refr_now(display_);
  }
  ESP_LOGI(kLogTag, "screen -> settings, reason=%s", reason != nullptr ? reason : "none");
}

void DisplayTask::render_screen_off(const char* reason) {
  touch_enabled_ = false;
  current_screen_ = ScreenKind::ScreenOff;
  touch_irq_pending_ = false;
  touch_tracking_active_ = false;
  reset_edge_swipe();
  (void) twatch::bsp::lcd_fill_color(0x0000U);
  if (watchface_screen_ != nullptr) {
    lv_screen_load(watchface_screen_);
    lv_obj_invalidate(watchface_screen_);
    lv_refr_now(display_);
  }
  ESP_LOGI(kLogTag, "screen off, reason=%s", reason != nullptr ? reason : "none");
}

void DisplayTask::handle_event(const DisplayEvent& event) {
  switch (event.id) {
    case DisplayMessage::ShowWatchface:
      render_watchface(event.reason);
      break;
    case DisplayMessage::ShowPowerMenu:
      render_power_menu(event.reason);
      break;
    case DisplayMessage::ShowSettings:
      render_settings(event.reason);
      break;
    case DisplayMessage::ScreenOff:
      render_screen_off(event.reason);
      break;
    case DisplayMessage::TouchInterrupt:
      touch_irq_pending_ = event.value == 0;
      break;
    case DisplayMessage::UpdatePowerSummary:
      power_summary_ = event.power_summary;
      power_summary_valid_ = true;
      update_watchface_power_labels();
      break;
    case DisplayMessage::UpdateTimeSummary:
      time_summary_ = event.time_summary;
      time_summary_valid_ = true;
      update_watchface_time_labels();
      break;
    case DisplayMessage::RtcSetFailed:
      if (settings_status_label_ != nullptr) {
        lv_label_set_text(settings_status_label_, "Save failed");
      }
      break;
  }
}

void DisplayTask::run() {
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
    DisplayEvent event {};
    if (xQueueReceive(queue_, &event, pdMS_TO_TICKS(wait_ms)) == pdTRUE) {
      handle_event(event);
    }
    wait_ms = clamp_delay_ms(lv_timer_handler());
  }
}

}  // namespace

namespace twatch::app {

bool app_display_start() {
  return display_task().start();
}

bool app_display_show_watchface(const char* reason) {
  return display_task().post(DisplayMessage::ShowWatchface, reason);
}

bool app_display_show_power_menu(const char* reason) {
  return display_task().post(DisplayMessage::ShowPowerMenu, reason);
}

bool app_display_show_settings(const char* reason) {
  return display_task().post(DisplayMessage::ShowSettings, reason);
}

bool app_display_note_sleep(const char* reason) {
  return display_task().post(DisplayMessage::ScreenOff, reason);
}

bool app_display_notify_touch_interrupt(uint32_t tick, uint32_t level) {
  (void) tick;
  return display_task().post(DisplayMessage::TouchInterrupt, nullptr, level);
}

bool app_display_update_power_summary(const DisplayPowerSummary& summary, const char* reason) {
  DisplayEvent event {
      DisplayMessage::UpdatePowerSummary,
      reason,
      0,
      summary,
      {},
  };
  return display_task().post(event);
}

bool app_display_update_time_summary(const DisplayTimeSummary& summary, const char* reason) {
  DisplayEvent event {
      DisplayMessage::UpdateTimeSummary,
      reason,
      0,
      {},
      summary,
  };
  return display_task().post(event);
}

bool app_display_notify_rtc_set_failed(const char* reason) {
  return display_task().post(DisplayMessage::RtcSetFailed, reason);
}

}  // namespace twatch::app
