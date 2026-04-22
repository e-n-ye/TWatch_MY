#include "app_system.h"

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "app_events.h"
#include "app_system_task.h"
#include "bsp_board.h"
#include "bsp_bma423.h"
#include "bsp_bus_i2c.h"
#include "bsp_drv2605.h"
#include "bsp_isr.h"
#include "bsp_pmu.h"
#include "bsp_rtc.h"
#include "bsp_touch.h"
#include "display/display_facade.h"

namespace {

constexpr char kLogTag[] = "app_system";

bool translate_interrupt_source(twatch::bsp::InterruptSource source,
                                twatch::app::SystemMessage* message) {
  if (message == nullptr) {
    return false;
  }

  using twatch::app::SystemMessage;
  using twatch::bsp::InterruptSource;

  switch (source) {
    case InterruptSource::Touch:
      *message = SystemMessage::TouchInterruptDetected;
      return true;
    case InterruptSource::Rtc:
      *message = SystemMessage::RtcInterruptDetected;
      return true;
    case InterruptSource::Pmu:
      *message = SystemMessage::PmuInterruptDetected;
      return true;
    case InterruptSource::Motion:
      *message = SystemMessage::MotionInterruptDetected;
      return true;
    default:
      return false;
  }
}

bool on_interrupt_fact(const twatch::bsp::InterruptFact& fact,
                       void*,
                       BaseType_t* higher_priority_task_woken) {
  twatch::app::SystemMessage message {};
  if (!translate_interrupt_source(fact.source, &message)) {
    return false;
  }

  const twatch::app::SystemEvent event {
      message,
      fact.tick,
      fact.level,
  };
  return twatch::app::system_task().post_from_isr(event, higher_priority_task_woken);
}

}  // namespace

namespace twatch::app {

void app_system_start() {
  auto& task = system_task();
  task.start();

  bsp::isr_register_fact_sink(&on_interrupt_fact, nullptr);
  bsp::board_init();
  bsp::bus_i2c_init();

  const auto pmu_status = bsp::pmu_init();
  if (pmu_status != bsp::PmuInitStatus::Ok) {
    ESP_LOGE(kLogTag, "pmu init failed: status=%u", static_cast<unsigned>(pmu_status));
  }

  if (pmu_status == bsp::PmuInitStatus::Ok &&
      !bsp::pmu_set_drv2605_power_enabled(true)) {
    ESP_LOGE(kLogTag, "drv2605 rail enable failed");
  }

  const auto drv2605_status = bsp::drv2605_init();
  if (drv2605_status != bsp::Drv2605InitStatus::Ok) {
    ESP_LOGE(kLogTag, "drv2605 init failed: status=%u", static_cast<unsigned>(drv2605_status));
  }

  const auto rtc_status = bsp::rtc_init();
  if (rtc_status != bsp::RtcInitStatus::Ok) {
    ESP_LOGE(kLogTag, "rtc init failed: status=%u", static_cast<unsigned>(rtc_status));
  }

  const auto bma423_status = bsp::bma423_init();
  if (bma423_status != bsp::Bma423InitStatus::Ok) {
    ESP_LOGE(kLogTag, "bma423 init failed: status=%u", static_cast<unsigned>(bma423_status));
  }

  if (!bsp::touch_init()) {
    ESP_LOGE(kLogTag, "touch init failed");
  }

  if (!display::start()) {
    ESP_LOGE(kLogTag, "display init failed");
  }

  const SystemEvent boot_event {
      SystemMessage::BootCompleted,
      static_cast<uint32_t>(xTaskGetTickCount()),
      0,
  };
  task.post(boot_event, pdMS_TO_TICKS(10));
}

}  // namespace twatch::app
