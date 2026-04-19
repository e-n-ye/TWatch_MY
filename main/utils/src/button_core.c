#include "button_core.h"

void button_core_init(button_core_t* button) {
  if (button == 0) {
    return;
  }

  button->state = BUTTON_CORE_IDLE;
}

button_core_event_t button_core_update(button_core_t* button, bool is_pressed) {
  if (button == 0) {
    return BUTTON_CORE_EVENT_NONE;
  }

  if (button->state == BUTTON_CORE_IDLE && is_pressed) {
    button->state = BUTTON_CORE_PRESSED;
    return BUTTON_CORE_EVENT_PRESSED;
  }

  if (button->state == BUTTON_CORE_PRESSED && !is_pressed) {
    button->state = BUTTON_CORE_IDLE;
    return BUTTON_CORE_EVENT_RELEASED;
  }

  return BUTTON_CORE_EVENT_NONE;
}
