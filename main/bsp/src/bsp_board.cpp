#include "bsp_board.h"

#include <driver/gpio.h>
#include <esp_log.h>

#include "bsp_isr.h"

namespace {

constexpr char kLogTag[] = "bsp_board";
bool g_backlight_enabled = false;

constexpr twatch::bsp::BoardConfig kBoardConfig {
    "TTGO T-Watch S3",
    240U,  // tft_width
    240U,  // tft_height
    -1,    // tft_miso
    13,   // tft_mosi
    18,   // tft_sclk
    12,   // tft_cs
    38,   // tft_dc
    -1,   // tft_reset
    45,   // tft_backlight
    39,   // touch_sda
    40,   // touch_scl
    16,   // touch_int
    0,    // i2c_port
    10,   // i2c_sda
    11,   // i2c_scl
    400000U,
    17,   // rtc_int
    21,   // pmu_int
    14,   // bma423_int
};

void configure_interrupt_inputs() {
  const uint64_t active_low_irq_mask =
      (1ULL << kBoardConfig.touch_int) |
      (1ULL << kBoardConfig.rtc_int) |
      (1ULL << kBoardConfig.pmu_int);

  gpio_config_t active_low_irq_config {};
  active_low_irq_config.pin_bit_mask = active_low_irq_mask;
  active_low_irq_config.mode = GPIO_MODE_INPUT;
  active_low_irq_config.pull_up_en = GPIO_PULLUP_ENABLE;
  active_low_irq_config.pull_down_en = GPIO_PULLDOWN_DISABLE;
  active_low_irq_config.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&active_low_irq_config);

  gpio_config_t motion_irq_config {};
  motion_irq_config.pin_bit_mask = (1ULL << kBoardConfig.bma423_int);
  motion_irq_config.mode = GPIO_MODE_INPUT;
  motion_irq_config.pull_up_en = GPIO_PULLUP_DISABLE;
  motion_irq_config.pull_down_en = GPIO_PULLDOWN_ENABLE;
  motion_irq_config.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&motion_irq_config);
}

void configure_output_defaults() {
  gpio_config_t output_config {};
  output_config.pin_bit_mask = (1ULL << kBoardConfig.tft_backlight);
  output_config.mode = GPIO_MODE_OUTPUT;
  output_config.pull_up_en = GPIO_PULLUP_DISABLE;
  output_config.pull_down_en = GPIO_PULLDOWN_DISABLE;
  output_config.intr_type = GPIO_INTR_DISABLE;
  gpio_config(&output_config);
  gpio_set_level(static_cast<gpio_num_t>(kBoardConfig.tft_backlight), 0);
  g_backlight_enabled = false;
}

}  // namespace

namespace twatch::bsp {

const BoardConfig& board_config() {
  return kBoardConfig;
}

void board_init() {
  configure_interrupt_inputs();
  configure_output_defaults();

  ESP_LOGI(kLogTag,
           "board init: %s, i2c=%d/%d, touch_irq=%d, pmu_irq=%d",
           kBoardConfig.name,
           kBoardConfig.i2c_sda,
           kBoardConfig.i2c_scl,
           kBoardConfig.touch_int,
           kBoardConfig.pmu_int);
  isr_init();
}

void board_backlight_set(bool enabled) {
  gpio_set_level(static_cast<gpio_num_t>(kBoardConfig.tft_backlight), enabled ? 1 : 0);
  g_backlight_enabled = enabled;
  ESP_LOGI(kLogTag, "backlight %s", enabled ? "on" : "off");
}

bool board_backlight_is_enabled() {
  return g_backlight_enabled;
}

}  // namespace twatch::bsp
