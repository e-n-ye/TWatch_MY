#pragma once

#include <cstdint>

#include <lvgl.h>

#include "app_events.h"
#include "display/display_contracts.h"

namespace twatch::app::display {

enum class ScreenId : uint8_t {
  Watchface = 0,
  PowerMenu = 1,
  Settings = 2,
  ScreenOff = 3,
};

class ScreenRuntime {
 public:
  virtual ~ScreenRuntime() = default;
  virtual void prepare_screen_load(lv_obj_t* root) = 0;
};

class ScreenActions {
 public:
  virtual ~ScreenActions() = default;
  virtual bool post_ui_action(twatch::app::UiAction action) = 0;
  virtual bool post_haptic_request(twatch::app::HapticPattern pattern) = 0;
  virtual bool post_rtc_set_request(uint16_t year,
                                    uint8_t month,
                                    uint8_t day,
                                    uint8_t hour,
                                    uint8_t minute) = 0;
};

// Screen owns the LVGL subtree rooted at root(). The ScreenManager owns the Screen instance.
// root() must only be created, mutated, and destroyed on the display task / LVGL thread.
class Screen {
 public:
  Screen(ScreenRuntime& runtime, ScreenActions& actions)
      : runtime_(runtime), actions_(actions) {}
  virtual ~Screen() = default;

  virtual ScreenId id() const = 0;
  virtual bool ensure_created() = 0;
  virtual void show(const char* reason) = 0;
  virtual void hide() = 0;
  virtual void update() {}
  virtual void handle_event(const twatch::app::DisplayEvent& event) = 0;

  virtual bool supports_edge_back() const {
    return false;
  }

  virtual lv_obj_t* root() const = 0;
  virtual lv_obj_t* edge_back_content_root() const {
    return nullptr;
  }
  virtual lv_obj_t* edge_back_hint_root() const {
    return nullptr;
  }

 protected:
  ScreenRuntime& runtime_;
  ScreenActions& actions_;
};

void style_screen_black(lv_obj_t* screen);

}  // namespace twatch::app::display
