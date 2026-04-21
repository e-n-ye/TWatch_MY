#include "display/display_facade.h"

#include "display/display_app.h"

namespace twatch::app::display {

bool start() {
  return display_app().start();
}

bool show_watchface(const char* reason) {
  return display_app().post(twatch::app::DisplayMessage::ShowWatchface, reason);
}

bool show_power_menu(const char* reason) {
  return display_app().post(twatch::app::DisplayMessage::ShowPowerMenu, reason);
}

bool show_settings(const char* reason) {
  return display_app().post(twatch::app::DisplayMessage::ShowSettings, reason);
}

bool show_screen_off(const char* reason) {
  return display_app().post(twatch::app::DisplayMessage::ShowScreenOff, reason);
}

bool notify_touch_interrupt(uint32_t tick, uint32_t level) {
  (void) tick;
  return display_app().post(twatch::app::DisplayMessage::TouchInterrupt, nullptr, level);
}

bool update_power_summary(const twatch::app::DisplayPowerSummary& summary, const char* reason) {
  const twatch::app::DisplayEvent event {
      twatch::app::DisplayMessage::UpdatePowerSummary,
      reason,
      0,
      summary,
      {},
  };
  return display_app().post(event);
}

bool update_time_summary(const twatch::app::DisplayTimeSummary& summary, const char* reason) {
  const twatch::app::DisplayEvent event {
      twatch::app::DisplayMessage::UpdateTimeSummary,
      reason,
      0,
      {},
      summary,
  };
  return display_app().post(event);
}

bool notify_rtc_set_failed(const char* reason) {
  return display_app().post(twatch::app::DisplayMessage::RtcSetFailed, reason);
}

}  // namespace twatch::app::display
