#include "display/screens/screen_off_screen.h"

namespace twatch::app::display {

ScreenOffScreen::ScreenOffScreen(ScreenRuntime& runtime, ScreenActions& actions)
    : Screen(runtime, actions) {}

ScreenId ScreenOffScreen::id() const {
  return ScreenId::ScreenOff;
}

bool ScreenOffScreen::ensure_created() {
  if (root_ != nullptr) {
    return true;
  }

  root_ = lv_obj_create(nullptr);
  if (root_ == nullptr) {
    return false;
  }

  style_screen_black(root_);
  lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
  return true;
}

void ScreenOffScreen::show(const char*) {
  runtime_.prepare_screen_load(root_);
}

void ScreenOffScreen::hide() {}

void ScreenOffScreen::handle_event(const twatch::app::DisplayEvent&) {}

lv_obj_t* ScreenOffScreen::root() const {
  return root_;
}

}  // namespace twatch::app::display
