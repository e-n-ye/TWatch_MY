#pragma once

#include <lvgl.h>

#include "display/screen.h"

namespace twatch::app::display {

class WatchfaceScreen : public Screen {
 public:
  WatchfaceScreen(ScreenRuntime& runtime, ScreenActions& actions);

  ScreenId id() const override;
  bool ensure_created() override;
  void show(const char* reason) override;
  void hide() override;
  void handle_event(const twatch::app::DisplayEvent& event) override;
  lv_obj_t* root() const override;

 private:
  static void SettingsButtonEventCb(lv_event_t* event);
  void UpdateTimeLabels();
  void UpdatePowerLabels();

  lv_obj_t* root_ = nullptr;
  lv_obj_t* time_label_ = nullptr;
  lv_obj_t* subtitle_label_ = nullptr;
  lv_obj_t* power_label_ = nullptr;
  lv_obj_t* hint_label_ = nullptr;
  lv_obj_t* settings_button_ = nullptr;
  bool power_summary_valid_ = false;
  twatch::app::DisplayPowerSummary power_summary_ {};
  bool time_summary_valid_ = false;
  twatch::app::DisplayTimeSummary time_summary_ {};
};

}  // namespace twatch::app::display
