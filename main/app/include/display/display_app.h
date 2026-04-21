#pragma once

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include <memory>

#include <lvgl.h>

#include "display/display_contracts.h"
#include "display/screen.h"
#include "display/screen_manager.h"

namespace twatch::app::display {

class EdgeBackGesture;

class DisplayApp : public ScreenRuntime, public ScreenActions {
 public:
  bool start();
  bool post(twatch::app::DisplayMessage message, const char* reason = nullptr, uint32_t value = 0);
  bool post(const twatch::app::DisplayEvent& event);

  void prepare_screen_load(lv_obj_t* root) override;
  bool post_ui_action(twatch::app::UiAction action) override;
  bool post_haptic_request(twatch::app::HapticPattern pattern) override;
  bool post_rtc_set_request(uint16_t year,
                            uint8_t month,
                            uint8_t day,
                            uint8_t hour,
                            uint8_t minute) override;

 private:
  static void task_entry(void* context);
  static void lvgl_tick_cb(void* context);
  static void lvgl_flush_cb(lv_display_t* display, const lv_area_t* area, uint8_t* px_map);
  static bool on_lcd_flush_done(void* user_ctx);
  static void lvgl_touch_read_cb(lv_indev_t* indev, lv_indev_data_t* data);

  bool init_runtime();
  bool register_screens();
  void read_touch(lv_indev_data_t* data);
  void handle_event(const twatch::app::DisplayEvent& event);
  void run();

  QueueHandle_t queue_ = nullptr;
  TaskHandle_t task_handle_ = nullptr;
  TaskHandle_t startup_waiter_ = nullptr;
  lv_display_t* display_ = nullptr;
  lv_indev_t* touch_indev_ = nullptr;
  esp_timer_handle_t tick_timer_ = nullptr;
  void* draw_buffer_1_ = nullptr;
  void* draw_buffer_2_ = nullptr;
  size_t draw_buffer_size_ = 0;
  bool ready_ = false;
  bool touch_enabled_ = false;
  bool touch_irq_pending_ = false;
  bool touch_tracking_active_ = false;
  ScreenManager screen_manager_ {};
  std::unique_ptr<EdgeBackGesture> edge_back_gesture_ {};
};

DisplayApp& display_app();

}  // namespace twatch::app::display
