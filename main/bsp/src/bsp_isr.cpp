#include "bsp_isr.h"

#include <driver/gpio.h>
#include <esp_err.h>
#include <esp_log.h>

#include "bsp_board.h"

namespace {

constexpr char kLogTag[] = "bsp_isr";

struct InterruptRoute {
  gpio_num_t pin;
  twatch::bsp::InterruptSource source;
  gpio_int_type_t trigger;
  const char* name;
};

bool g_isr_service_installed = false;
twatch::bsp::InterruptFactSink g_fact_sink = nullptr;
void* g_fact_sink_context = nullptr;
InterruptRoute g_routes[] = {
    {GPIO_NUM_NC, twatch::bsp::InterruptSource::Touch, GPIO_INTR_NEGEDGE, "touch"},
    {GPIO_NUM_NC, twatch::bsp::InterruptSource::Rtc, GPIO_INTR_NEGEDGE, "rtc"},
    {GPIO_NUM_NC, twatch::bsp::InterruptSource::Pmu, GPIO_INTR_NEGEDGE, "pmu"},
    {GPIO_NUM_NC, twatch::bsp::InterruptSource::Motion, GPIO_INTR_POSEDGE, "motion"},
};

void gpio_interrupt_handler(void* arg) {
  const auto* route = static_cast<const InterruptRoute*>(arg);
  if (route == nullptr || g_fact_sink == nullptr) {
    return;
  }

  const twatch::bsp::InterruptFact fact {
      route->source,
      static_cast<uint32_t>(xTaskGetTickCountFromISR()),
      static_cast<uint32_t>(gpio_get_level(route->pin)),
  };

  BaseType_t higher_priority_task_woken = pdFALSE;
  const bool posted = g_fact_sink(fact, g_fact_sink_context, &higher_priority_task_woken);
  if (posted && higher_priority_task_woken == pdTRUE) {
    portYIELD_FROM_ISR();
  }
}

void configure_route(const InterruptRoute& route) {
  const esp_err_t intr_result = gpio_set_intr_type(route.pin, route.trigger);
  if (intr_result != ESP_OK) {
    ESP_LOGE(kLogTag, "failed to set interrupt type for %s: %s",
             route.name,
             esp_err_to_name(intr_result));
    return;
  }

  const esp_err_t add_result =
      gpio_isr_handler_add(route.pin, &gpio_interrupt_handler, const_cast<InterruptRoute*>(&route));
  if (add_result != ESP_OK) {
    ESP_LOGE(kLogTag, "failed to add handler for %s: %s",
             route.name,
             esp_err_to_name(add_result));
  }
}

}  // namespace

namespace twatch::bsp {

void isr_register_fact_sink(InterruptFactSink sink, void* context) {
  g_fact_sink = sink;
  g_fact_sink_context = context;
}

void isr_init() {
  const auto& config = board_config();
  g_routes[0].pin = static_cast<gpio_num_t>(config.touch_int);
  g_routes[1].pin = static_cast<gpio_num_t>(config.rtc_int);
  g_routes[2].pin = static_cast<gpio_num_t>(config.pmu_int);
  g_routes[3].pin = static_cast<gpio_num_t>(config.bma423_int);

  if (!g_isr_service_installed) {
    const esp_err_t install_result = gpio_install_isr_service(0);
    if (install_result != ESP_OK && install_result != ESP_ERR_INVALID_STATE) {
      ESP_LOGE(kLogTag, "failed to install gpio isr service: %s", esp_err_to_name(install_result));
      return;
    }
    g_isr_service_installed = true;
  }

  for (const auto& route : g_routes) {
    const esp_err_t remove_result = gpio_isr_handler_remove(route.pin);
    if (remove_result != ESP_OK && remove_result != ESP_ERR_INVALID_STATE) {
      ESP_LOGW(kLogTag, "failed to remove previous handler for %s: %s",
               route.name,
               esp_err_to_name(remove_result));
    }
    configure_route(route);
  }

  ESP_LOGI(kLogTag,
           "centralized isr routing ready: touch=%d(negedge) rtc=%d(negedge) pmu=%d(negedge) motion=%d(posedge)",
           static_cast<int>(board_config().touch_int),
           static_cast<int>(board_config().rtc_int),
           static_cast<int>(board_config().pmu_int),
           static_cast<int>(board_config().bma423_int));
}

}  // namespace twatch::bsp
