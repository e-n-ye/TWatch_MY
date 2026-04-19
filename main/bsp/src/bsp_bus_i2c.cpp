#include "bsp_bus_i2c.h"

#include <esp_err.h>
#include <driver/i2c.h>
#include <esp_log.h>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "bsp_board.h"

namespace {

constexpr char kLogTag[] = "bsp_bus_i2c";
constexpr uint32_t kQueueDepth = 8;
constexpr uint32_t kStackBytes = 4096;
constexpr UBaseType_t kPriority = 6;

struct I2cTransaction {
  twatch::bsp::I2cRequest request;
  TaskHandle_t waiter;
};

QueueHandle_t g_queue = nullptr;
TaskHandle_t g_task = nullptr;
bool g_bus_ready = false;

TickType_t to_ticks(uint32_t timeout_ms) {
  if (timeout_ms == 0U) {
    return 0;
  }
  return pdMS_TO_TICKS(timeout_ms);
}

twatch::bsp::I2cStatus from_esp_err(esp_err_t err) {
  switch (err) {
    case ESP_OK:
      return twatch::bsp::I2cStatus::Ok;
    case ESP_ERR_TIMEOUT:
      return twatch::bsp::I2cStatus::Timeout;
    case ESP_ERR_INVALID_ARG:
      return twatch::bsp::I2cStatus::InvalidArgument;
    default:
      return twatch::bsp::I2cStatus::DriverError;
  }
}

bool is_request_valid(const twatch::bsp::I2cRequest& request) {
  if (request.device_address == 0U || request.device_address >= 0x80U) {
    return false;
  }

  switch (request.operation) {
    case twatch::bsp::I2cOperation::Read:
      return request.rx_data != nullptr && request.rx_size > 0U;
    case twatch::bsp::I2cOperation::Write:
      return request.tx_data != nullptr && request.tx_size > 0U;
    case twatch::bsp::I2cOperation::WriteRead:
      return request.tx_data != nullptr && request.tx_size > 0U &&
             request.rx_data != nullptr && request.rx_size > 0U;
    default:
      return false;
  }
}

twatch::bsp::I2cStatus execute_transaction(const twatch::bsp::I2cRequest& request) {
  const auto& board = twatch::bsp::board_config();
  const TickType_t timeout_ticks = to_ticks(request.timeout_ms);

  esp_err_t err = ESP_ERR_INVALID_ARG;
  switch (request.operation) {
    case twatch::bsp::I2cOperation::Read:
      err = i2c_master_read_from_device(static_cast<i2c_port_t>(board.i2c_port),
                                        request.device_address,
                                        request.rx_data,
                                        request.rx_size,
                                        timeout_ticks);
      break;
    case twatch::bsp::I2cOperation::Write:
      err = i2c_master_write_to_device(static_cast<i2c_port_t>(board.i2c_port),
                                       request.device_address,
                                       request.tx_data,
                                       request.tx_size,
                                       timeout_ticks);
      break;
    case twatch::bsp::I2cOperation::WriteRead:
      err = i2c_master_write_read_device(static_cast<i2c_port_t>(board.i2c_port),
                                         request.device_address,
                                         request.tx_data,
                                         request.tx_size,
                                         request.rx_data,
                                         request.rx_size,
                                         timeout_ticks);
      break;
    default:
      return twatch::bsp::I2cStatus::InvalidArgument;
  }

  if (err != ESP_OK) {
    ESP_LOGW(kLogTag,
             "i2c transaction failed: addr=0x%02x op=%u err=%s sda=%d scl=%d",
             request.device_address,
             static_cast<unsigned>(request.operation),
             esp_err_to_name(err),
             board.i2c_sda,
             board.i2c_scl);
  }

  return from_esp_err(err);
}

void worker_task(void* context) {
  (void)context;
  ESP_LOGI(kLogTag, "i2c gatekeeper task started");

  while (true) {
    I2cTransaction transaction {};
    if (xQueueReceive(g_queue, &transaction, portMAX_DELAY) != pdTRUE) {
      continue;
    }

    const auto status = execute_transaction(transaction.request);
    if (transaction.waiter != nullptr) {
      xTaskNotify(transaction.waiter,
                  static_cast<uint32_t>(status),
                  eSetValueWithOverwrite);
    }
  }
}

}  // namespace

namespace twatch::bsp {

void bus_i2c_init() {
  if (g_bus_ready) {
    return;
  }

  const auto& board = board_config();
  i2c_config_t config {};
  config.mode = I2C_MODE_MASTER;
  config.sda_io_num = board.i2c_sda;
  config.scl_io_num = board.i2c_scl;
  config.sda_pullup_en = GPIO_PULLUP_ENABLE;
  config.scl_pullup_en = GPIO_PULLUP_ENABLE;
  config.master.clk_speed = board.i2c_clock_hz;
  config.clk_flags = 0;

  const auto port = static_cast<i2c_port_t>(board.i2c_port);
  ESP_ERROR_CHECK(i2c_param_config(port, &config));
  ESP_ERROR_CHECK(i2c_driver_install(port, I2C_MODE_MASTER, 0, 0, 0));

  g_queue = xQueueCreate(kQueueDepth, sizeof(I2cTransaction));
  configASSERT(g_queue != nullptr);

  const BaseType_t task_result =
      xTaskCreate(&worker_task, "bsp_i2c", kStackBytes, nullptr, kPriority, &g_task);
  configASSERT(task_result == pdPASS);

  g_bus_ready = true;
  ESP_LOGI(kLogTag,
           "i2c gatekeeper ready: sda=%d scl=%d hz=%u",
           board.i2c_sda,
           board.i2c_scl,
           board.i2c_clock_hz);
}

I2cStatus bus_i2c_submit(const I2cRequest& request) {
  if (!g_bus_ready) {
    return I2cStatus::NotReady;
  }

  if (!is_request_valid(request)) {
    return I2cStatus::InvalidArgument;
  }

  if (xTaskGetSchedulerState() != taskSCHEDULER_RUNNING) {
    return I2cStatus::NotReady;
  }

  if (xPortInIsrContext()) {
    return I2cStatus::InvalidCaller;
  }

  I2cTransaction transaction {};
  transaction.request = request;
  transaction.waiter = xTaskGetCurrentTaskHandle();

  const TickType_t timeout_ticks = to_ticks(request.timeout_ms);
  if (xQueueSend(g_queue, &transaction, timeout_ticks) != pdTRUE) {
    return I2cStatus::Timeout;
  }

  uint32_t notify_value = static_cast<uint32_t>(I2cStatus::DriverError);
  if (xTaskNotifyWait(0, 0xFFFFFFFFUL, &notify_value, timeout_ticks) != pdTRUE) {
    return I2cStatus::Timeout;
  }

  return static_cast<I2cStatus>(notify_value);
}

}  // namespace twatch::bsp
