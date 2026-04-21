#pragma once

#include <lvgl.h>

#include "display/screen.h"

namespace twatch::app::display {

class EdgeBackGesture {
 public:
  explicit EdgeBackGesture(ScreenActions& actions) : actions_(actions) {}

  void reset();
  bool handle(Screen* screen, const lv_point_t& point, bool pressed, bool touch_tracking_active);

 private:
  void update_visuals(Screen* screen, int16_t dx);
  void clear_visuals(Screen* screen);

  ScreenActions& actions_;
  Screen* active_screen_ = nullptr;
  bool candidate_ = false;
  bool triggered_ = false;
  bool commit_ready_ = false;
  lv_point_t start_ {0, 0};
  lv_point_t last_point_ {0, 0};
};

}  // namespace twatch::app::display
