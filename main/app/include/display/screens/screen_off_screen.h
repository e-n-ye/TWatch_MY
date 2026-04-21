#pragma once

#include <lvgl.h>

#include "display/screen.h"

namespace twatch::app::display {

class ScreenOffScreen : public Screen {
 public:
  ScreenOffScreen(ScreenRuntime& runtime, ScreenActions& actions);

  ScreenId id() const override;
  bool ensure_created() override;
  void show(const char* reason) override;
  void hide() override;
  void handle_event(const twatch::app::DisplayEvent& event) override;
  lv_obj_t* root() const override;

 private:
  lv_obj_t* root_ = nullptr;
};

}  // namespace twatch::app::display
