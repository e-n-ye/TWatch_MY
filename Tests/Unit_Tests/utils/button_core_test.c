#include <assert.h>

#include "button_core.h"

static void button_core_emits_press_and_release(void) {
  button_core_t button;

  button_core_init(&button);
  assert(button_core_update(&button, true) == BUTTON_CORE_EVENT_PRESSED);
  assert(button_core_update(&button, true) == BUTTON_CORE_EVENT_NONE);
  assert(button_core_update(&button, false) == BUTTON_CORE_EVENT_RELEASED);
}

int main(void) {
  button_core_emits_press_and_release();
  return 0;
}
