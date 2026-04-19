#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  BUTTON_CORE_IDLE = 0,
  BUTTON_CORE_PRESSED = 1,
} button_core_state_t;

typedef enum {
  BUTTON_CORE_EVENT_NONE = 0,
  BUTTON_CORE_EVENT_PRESSED = 1,
  BUTTON_CORE_EVENT_RELEASED = 2,
} button_core_event_t;

typedef struct {
  button_core_state_t state;
} button_core_t;

void button_core_init(button_core_t* button);
button_core_event_t button_core_update(button_core_t* button, bool is_pressed);

#ifdef __cplusplus
}
#endif
