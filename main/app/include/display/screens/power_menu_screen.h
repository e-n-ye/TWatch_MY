#pragma once

#include <lvgl.h>

#include "display/screen.h"

namespace twatch::app::display {

class PowerMenuScreen : public Screen {
 public:
  PowerMenuScreen(ScreenRuntime& runtime, ScreenActions& actions);

  ScreenId id() const override;
  bool ensure_created() override;
  void show(const char* reason) override;
  void hide() override;
  void handle_event(const twatch::app::DisplayEvent& event) override;
  bool supports_edge_back() const override;
  lv_obj_t* root() const override;
  lv_obj_t* edge_back_content_root() const override;
  lv_obj_t* edge_back_hint_root() const override;

 private:
  static void ButtonEventCb(lv_event_t* event);
  lv_obj_t* CreateActionButton(lv_obj_t* parent,
                               const char* text,
                               twatch::app::UiAction action,
                               uint32_t background_color);

  lv_obj_t* root_ = nullptr;
  lv_obj_t* content_ = nullptr;
  lv_obj_t* edge_hint_ = nullptr;
};

}  // namespace twatch::app::display
