#include "bsp_touch.h"

#include <driver/gpio.h>
#include <driver/i2c.h>
#include <esp_log.h>
#include <freertos/task.h>

#include "bsp_board.h"

namespace {

constexpr char kLogTag[] = "bsp_touch";
constexpr i2c_port_t kTouchI2cPort = I2C_NUM_1;
constexpr uint8_t kTouchAddress = 0x38;
constexpr gpio_num_t kTouchResetPin = GPIO_NUM_NC;
constexpr uint8_t kRegDeviceMode = 0x00;
constexpr uint8_t kRegThreshold = 0x80;
constexpr uint8_t kRegInterruptMode = 0xA4;
constexpr uint8_t kRegChipId = 0xA3;
constexpr uint8_t kRegFirmwareVersion = 0xA6;
constexpr uint8_t kRegVendorId = 0xA8;
constexpr uint8_t kExpectedVendorId = 0x11;
constexpr uint8_t kThreshold = 60;

bool g_ready = false;

bool write_register(uint8_t reg, uint8_t value) {
  const uint8_t payload[] = {reg, value};
  return i2c_master_write_to_device(kTouchI2cPort,
                                    kTouchAddress,
                                    payload,
                                    sizeof(payload),
                                    pdMS_TO_TICKS(100)) == ESP_OK;
}

bool read_register(uint8_t reg, uint8_t* value, size_t size) {
  if (value == nullptr || size == 0U) {
    return false;
  }

  return i2c_master_write_read_device(kTouchI2cPort,
                                      kTouchAddress,
                                      &reg,
                                      1,
                                      value,
                                      size,
                                      pdMS_TO_TICKS(100)) == ESP_OK;
}

void touch_reset() {
  if (kTouchResetPin == GPIO_NUM_NC) {
    return;
  }

  gpio_set_direction(kTouchResetPin, GPIO_MODE_OUTPUT);
  gpio_set_level(kTouchResetPin, 1);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level(kTouchResetPin, 0);
  vTaskDelay(pdMS_TO_TICKS(30));
  gpio_set_level(kTouchResetPin, 1);
  vTaskDelay(pdMS_TO_TICKS(160));
}

}  // namespace

namespace twatch::bsp {

bool touch_init() {
  if (g_ready) {
    return true;
  }

  const auto& board = board_config();

  gpio_config_t irq_config {};
  irq_config.pin_bit_mask = (1ULL << board.touch_int);
  irq_config.mode = GPIO_MODE_INPUT;
  irq_config.pull_up_en = GPIO_PULLUP_ENABLE;
  irq_config.pull_down_en = GPIO_PULLDOWN_DISABLE;
  irq_config.intr_type = GPIO_INTR_DISABLE;
  if (gpio_config(&irq_config) != ESP_OK) {
    ESP_LOGE(kLogTag, "touch irq gpio_config failed");
    return false;
  }

  i2c_config_t config {};
  config.mode = I2C_MODE_MASTER;
  config.sda_io_num = static_cast<gpio_num_t>(board.touch_sda);
  config.scl_io_num = static_cast<gpio_num_t>(board.touch_scl);
  config.sda_pullup_en = GPIO_PULLUP_ENABLE;
  config.scl_pullup_en = GPIO_PULLUP_ENABLE;
  config.master.clk_speed = 400000;

  if (i2c_param_config(kTouchI2cPort, &config) != ESP_OK) {
    ESP_LOGE(kLogTag, "i2c_param_config failed");
    return false;
  }

  const esp_err_t install_result = i2c_driver_install(kTouchI2cPort, config.mode, 0, 0, 0);
  if (install_result != ESP_OK && install_result != ESP_ERR_INVALID_STATE) {
    ESP_LOGE(kLogTag, "i2c_driver_install failed: err=0x%x", static_cast<unsigned>(install_result));
    return false;
  }

  touch_reset();

  uint8_t vendor_id = 0;
  uint8_t chip_id = 0;
  uint8_t firmware_version = 0;
  if (!read_register(kRegVendorId, &vendor_id, 1) ||
      !read_register(kRegChipId, &chip_id, 1) ||
      !read_register(kRegFirmwareVersion, &firmware_version, 1)) {
    ESP_LOGE(kLogTag, "failed to probe FT6X36");
    return false;
  }

  if (vendor_id != kExpectedVendorId) {
    ESP_LOGE(kLogTag, "unexpected FT6X36 vendor id: 0x%02x", vendor_id);
    return false;
  }

  if (!write_register(kRegThreshold, kThreshold)) {
    ESP_LOGW(kLogTag, "failed to program touch threshold");
  }
  // 0 = trigger interrupt whenever a touch is detected.
  if (!write_register(kRegInterruptMode, 0x00U)) {
    ESP_LOGW(kLogTag, "failed to program touch interrupt mode");
  }

  g_ready = true;
  ESP_LOGI(kLogTag,
           "ft6x36 ready: chip=0x%02x fw=0x%02x irq=%d i2c=%d/%d",
           chip_id,
           firmware_version,
           board.touch_int,
           board.touch_sda,
           board.touch_scl);
  return true;
}

bool touch_is_ready() {
  return g_ready;
}

bool touch_irq_is_asserted() {
  const auto& board = board_config();
  return gpio_get_level(static_cast<gpio_num_t>(board.touch_int)) == 0;
}

bool touch_read_sample(TouchSample* sample) {
  if (!g_ready || sample == nullptr) {
    return false;
  }

  uint8_t buffer[16] {};
  if (!read_register(kRegDeviceMode, buffer, sizeof(buffer))) {
    return false;
  }

  const uint8_t points = buffer[2] & 0x0FU;
  sample->points = points;
  sample->pressed = false;
  sample->x = 0;
  sample->y = 0;

  if (points == 0 || points == 0x0FU) {
    return true;
  }

  const uint16_t x = static_cast<uint16_t>(((buffer[3] & 0x0FU) << 8) | buffer[4]);
  const uint16_t y = static_cast<uint16_t>(((buffer[5] & 0x0FU) << 8) | buffer[6]);

  sample->pressed = true;
  sample->x = x;
  sample->y = y;
  return true;
}

}  // namespace twatch::bsp
