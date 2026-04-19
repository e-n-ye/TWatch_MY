#include "bsp_lcd.h"

#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "bsp_board.h"

namespace {

constexpr char kLogTag[] = "bsp_lcd";
constexpr spi_host_device_t kLcdHost = SPI2_HOST;
constexpr uint32_t kPixelClockHz = 20U * 1000U * 1000U;
constexpr uint32_t kCmdBits = 8U;
constexpr uint32_t kParamBits = 8U;
constexpr uint32_t kQueueDepth = 1U;
constexpr size_t kMaxTransferSize = 240U * 240U * sizeof(uint16_t);
constexpr int kPanelXGap = 0;
constexpr int kPanelYGap = 80;

twatch::bsp::LcdConfig g_lcd_config {
    240U,
    240U,
};
esp_lcd_panel_io_handle_t g_panel_io = nullptr;
esp_lcd_panel_handle_t g_panel = nullptr;
twatch::bsp::LcdFlushDoneCallback g_flush_done_callback = nullptr;
void* g_flush_done_ctx = nullptr;
uint16_t* g_fill_buffer = nullptr;
bool g_ready = false;

bool on_color_transfer_done(esp_lcd_panel_io_handle_t,
                            esp_lcd_panel_io_event_data_t*,
                            void* user_ctx) {
  if (g_flush_done_callback == nullptr) {
    return false;
  }
  return g_flush_done_callback(user_ctx);
}

bool configure_spi_bus() {
  const auto& board = twatch::bsp::board_config();
  spi_bus_config_t bus_config {};
  bus_config.sclk_io_num = board.tft_sclk;
  bus_config.mosi_io_num = board.tft_mosi;
  bus_config.miso_io_num = board.tft_miso;
  bus_config.quadwp_io_num = -1;
  bus_config.quadhd_io_num = -1;
  bus_config.max_transfer_sz = kMaxTransferSize;

  const esp_err_t err = spi_bus_initialize(kLcdHost, &bus_config, SPI_DMA_CH_AUTO);
  if (err != ESP_OK) {
    ESP_LOGE(kLogTag, "spi_bus_initialize failed: err=0x%x", static_cast<unsigned>(err));
    return false;
  }

  return true;
}

bool install_panel_io() {
  const auto& board = twatch::bsp::board_config();
  esp_lcd_panel_io_spi_config_t io_config {};
  io_config.cs_gpio_num = board.tft_cs;
  io_config.dc_gpio_num = board.tft_dc;
  io_config.spi_mode = 0;
  io_config.pclk_hz = kPixelClockHz;
  io_config.trans_queue_depth = kQueueDepth;
  io_config.lcd_cmd_bits = kCmdBits;
  io_config.lcd_param_bits = kParamBits;

  const esp_err_t err =
      esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(kLcdHost),
                               &io_config,
                               &g_panel_io);
  if (err != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_new_panel_io_spi failed: err=0x%x", static_cast<unsigned>(err));
    return false;
  }

  return true;
}

bool install_panel_driver() {
  const auto& board = twatch::bsp::board_config();
  esp_lcd_panel_dev_config_t panel_config {};
  panel_config.reset_gpio_num = board.tft_reset;
  panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
  panel_config.data_endian = LCD_RGB_DATA_ENDIAN_LITTLE;
  panel_config.bits_per_pixel = 16;

  const esp_err_t err = esp_lcd_new_panel_st7789(g_panel_io, &panel_config, &g_panel);
  if (err != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_new_panel_st7789 failed: err=0x%x", static_cast<unsigned>(err));
    return false;
  }

  return true;
}

bool initialize_panel() {
  if (esp_lcd_panel_reset(g_panel) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_reset failed");
    return false;
  }
  if (esp_lcd_panel_init(g_panel) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_init failed");
    return false;
  }
  if (!twatch::bsp::lcd_set_rotation(twatch::bsp::LcdRotation::Rotate180)) {
    return false;
  }
  if (esp_lcd_panel_set_gap(g_panel, kPanelXGap, kPanelYGap) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_set_gap failed");
    return false;
  }
  if (esp_lcd_panel_invert_color(g_panel, true) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_invert_color failed");
    return false;
  }
  if (esp_lcd_panel_disp_on_off(g_panel, true) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_disp_on_off failed");
    return false;
  }
  return true;
}

}  // namespace

namespace twatch::bsp {

const LcdConfig& lcd_config() {
  return g_lcd_config;
}

bool lcd_init() {
  if (g_ready) {
    return true;
  }

  const auto& board = board_config();
  g_lcd_config.width = static_cast<uint16_t>(board.tft_width);
  g_lcd_config.height = static_cast<uint16_t>(board.tft_height);
  if (g_fill_buffer == nullptr) {
    const size_t fill_buffer_bytes =
        static_cast<size_t>(g_lcd_config.width) * g_lcd_config.height * sizeof(uint16_t);
    g_fill_buffer = static_cast<uint16_t*>(
        heap_caps_malloc(fill_buffer_bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (g_fill_buffer == nullptr) {
      ESP_LOGE(kLogTag, "failed to allocate fill buffer");
      return false;
    }
  }

  if (!configure_spi_bus() || !install_panel_io() || !install_panel_driver() || !initialize_panel()) {
    return false;
  }

  g_ready = true;
  ESP_LOGI(kLogTag,
           "lcd ready: %ux%u spi_host=%d pins mosi=%d sclk=%d cs=%d dc=%d gap=%d/%d",
           static_cast<unsigned>(g_lcd_config.width),
           static_cast<unsigned>(g_lcd_config.height),
           static_cast<int>(kLcdHost),
           board.tft_mosi,
           board.tft_sclk,
           board.tft_cs,
           board.tft_dc,
           kPanelXGap,
           kPanelYGap);
  return true;
}

bool lcd_is_ready() {
  return g_ready;
}

bool lcd_register_flush_done_callback(LcdFlushDoneCallback callback, void* user_ctx) {
  if (g_panel_io == nullptr) {
    return false;
  }

  g_flush_done_callback = callback;
  g_flush_done_ctx = user_ctx;

  esp_lcd_panel_io_callbacks_t callbacks {};
  callbacks.on_color_trans_done = &on_color_transfer_done;
  const esp_err_t err = esp_lcd_panel_io_register_event_callbacks(g_panel_io, &callbacks, user_ctx);
  if (err != ESP_OK) {
    ESP_LOGE(kLogTag,
             "esp_lcd_panel_io_register_event_callbacks failed: err=0x%x",
             static_cast<unsigned>(err));
    return false;
  }

  return true;
}

bool lcd_draw_bitmap(int x_start, int y_start, int x_end, int y_end, const void* color_data) {
  if (!g_ready || g_panel == nullptr || color_data == nullptr) {
    return false;
  }

  const esp_err_t err = esp_lcd_panel_draw_bitmap(g_panel, x_start, y_start, x_end, y_end, color_data);
  if (err != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_draw_bitmap failed: err=0x%x", static_cast<unsigned>(err));
    return false;
  }

  return true;
}

bool lcd_fill_color(uint16_t rgb565) {
  if (!g_ready || g_panel == nullptr || g_fill_buffer == nullptr) {
    return false;
  }

  const size_t total_pixels = static_cast<size_t>(g_lcd_config.width) * g_lcd_config.height;
  for (size_t i = 0; i < total_pixels; ++i) {
    g_fill_buffer[i] = rgb565;
  }

  if (esp_lcd_panel_draw_bitmap(g_panel,
                                0,
                                0,
                                g_lcd_config.width,
                                g_lcd_config.height,
                                g_fill_buffer) != ESP_OK) {
    ESP_LOGE(kLogTag, "lcd full-screen fill failed");
    return false;
  }

  vTaskDelay(pdMS_TO_TICKS(20));
  return true;
}

bool lcd_set_rotation(LcdRotation rotation) {
  if (g_panel == nullptr) {
    return false;
  }

  bool swap_xy = false;
  bool mirror_x = false;
  bool mirror_y = false;

  switch (rotation) {
    case LcdRotation::Rotate0:
      swap_xy = false;
      mirror_x = false;
      mirror_y = false;
      break;
    case LcdRotation::Rotate90:
      swap_xy = true;
      mirror_x = true;
      mirror_y = false;
      break;
    case LcdRotation::Rotate180:
      swap_xy = false;
      mirror_x = true;
      mirror_y = true;
      break;
    case LcdRotation::Rotate270:
      swap_xy = true;
      mirror_x = false;
      mirror_y = true;
      break;
  }

  if (esp_lcd_panel_swap_xy(g_panel, swap_xy) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_swap_xy failed");
    return false;
  }
  if (esp_lcd_panel_mirror(g_panel, mirror_x, mirror_y) != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_mirror failed");
    return false;
  }

  return true;
}

bool lcd_display_on(bool enabled) {
  if (g_panel == nullptr) {
    return false;
  }

  const esp_err_t err = esp_lcd_panel_disp_on_off(g_panel, enabled);
  if (err != ESP_OK) {
    ESP_LOGE(kLogTag, "esp_lcd_panel_disp_on_off failed: err=0x%x", static_cast<unsigned>(err));
    return false;
  }

  return true;
}

}  // namespace twatch::bsp
