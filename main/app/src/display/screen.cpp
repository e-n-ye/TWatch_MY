#include "display/screen.h"

namespace twatch::app::display {

void style_screen_black(lv_obj_t* screen) {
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

}  // namespace twatch::app::display
