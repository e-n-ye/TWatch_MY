#pragma once

#include <cstdint>

#include <freertos/FreeRTOS.h>
#include <driver/gpio.h>

namespace twatch::bsp {

enum class InterruptSource : uint8_t {
  Touch,
  Rtc,
  Pmu,
  Motion,
};

struct InterruptFact {
  InterruptSource source;
  uint32_t tick;
  uint32_t level;
};

using InterruptFactSink = bool (*)(const InterruptFact& fact,
                                   void* context,
                                   BaseType_t* higher_priority_task_woken);

void isr_register_fact_sink(InterruptFactSink sink, void* context);
void isr_init();

}  // namespace twatch::bsp
