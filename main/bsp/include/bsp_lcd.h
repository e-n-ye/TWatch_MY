#pragma once

#include <cstdint>

namespace twatch::bsp {

struct LcdConfig {
  uint16_t width;
  uint16_t height;
};

enum class LcdRotation : uint8_t {
  Rotate0 = 0,
  Rotate90 = 1,
  Rotate180 = 2,
  Rotate270 = 3,
};

using LcdFlushDoneCallback = bool (*)(void* user_ctx);

const LcdConfig& lcd_config();
bool lcd_init();
bool lcd_is_ready();
bool lcd_register_flush_done_callback(LcdFlushDoneCallback callback, void* user_ctx);
bool lcd_draw_bitmap(int x_start, int y_start, int x_end, int y_end, const void* color_data);
bool lcd_fill_color(uint16_t rgb565);
bool lcd_set_rotation(LcdRotation rotation);
bool lcd_display_on(bool enabled);

}  // namespace twatch::bsp
