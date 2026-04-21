#include "display/screens/watchface_screen.h"

#include <cstdio>

#include <esp_log.h>

namespace {

constexpr char kLogTag[] = "app_view";

}  // namespace

namespace twatch::app::display {

WatchfaceScreen::WatchfaceScreen(ScreenRuntime& runtime, ScreenActions& actions)
    : Screen(runtime, actions) {}

ScreenId WatchfaceScreen::id() const {
  return ScreenId::Watchface;
}

bool WatchfaceScreen::ensure_created() {
  if (root_ != nullptr) {
    return true;
  }

  root_ = lv_obj_create(nullptr);
  if (root_ == nullptr) {
    return false;
  }

  style_screen_black(root_);
  lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* card = lv_obj_create(root_);
  if (card == nullptr) {
    return false;
  }
  lv_obj_set_size(card, 204, 156);
  lv_obj_center(card);
  lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(card, lv_color_hex(0x111111), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(card, 1, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(0x2E2E2E), 0);
  lv_obj_set_style_radius(card, 18, 0);
  lv_obj_set_style_pad_all(card, 16, 0);

  time_label_ = lv_label_create(card);
  subtitle_label_ = lv_label_create(card);
  power_label_ = lv_label_create(card);
  settings_button_ = lv_button_create(card);
  hint_label_ = lv_label_create(root_);
  if (time_label_ == nullptr ||
      subtitle_label_ == nullptr ||
      power_label_ == nullptr ||
      settings_button_ == nullptr ||
      hint_label_ == nullptr) {
    return false;
  }

  lv_label_set_text(time_label_, "--:--:--");
  lv_obj_set_style_text_font(time_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(time_label_, lv_color_hex(0xF5F5F5), 0);
  lv_obj_align(time_label_, LV_ALIGN_TOP_LEFT, 0, 0);

  lv_label_set_text(subtitle_label_, "Waiting for RTC time");
  lv_obj_set_style_text_font(subtitle_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(subtitle_label_, lv_color_hex(0xB0B0B0), 0);
  lv_obj_align_to(subtitle_label_, time_label_, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);

  lv_label_set_text(power_label_, "Power status unknown");
  lv_obj_set_style_text_font(power_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(power_label_, lv_color_hex(0x8FD1C7), 0);
  lv_obj_set_width(power_label_, 170);
  lv_label_set_long_mode(power_label_, LV_LABEL_LONG_WRAP);
  lv_obj_align_to(power_label_, subtitle_label_, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);

  lv_obj_set_size(settings_button_, 110, 30);
  lv_obj_set_style_bg_color(settings_button_, lv_color_hex(0x1F3C5A), 0);
  lv_obj_set_style_bg_opa(settings_button_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(settings_button_, 0, 0);
  lv_obj_set_style_radius(settings_button_, 10, 0);
  lv_obj_add_event_cb(settings_button_, &WatchfaceScreen::SettingsButtonEventCb, LV_EVENT_CLICKED, this);
  lv_obj_align_to(settings_button_, power_label_, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 12);

  lv_obj_t* settings_label = lv_label_create(settings_button_);
  if (settings_label == nullptr) {
    return false;
  }
  lv_label_set_text(settings_label, "Settings");
  lv_obj_set_style_text_font(settings_label, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(settings_label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_center(settings_label);

  lv_label_set_text(hint_label_, "Long press side button for menu");
  lv_obj_set_style_text_font(hint_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(hint_label_, lv_color_hex(0x707070), 0);
  lv_obj_align(hint_label_, LV_ALIGN_BOTTOM_MID, 0, -18);

  UpdateTimeLabels();
  UpdatePowerLabels();
  return true;
}

void WatchfaceScreen::show(const char*) {
  UpdateTimeLabels();
  UpdatePowerLabels();
  runtime_.prepare_screen_load(root_);
}

void WatchfaceScreen::hide() {}

void WatchfaceScreen::handle_event(const twatch::app::DisplayEvent& event) {
  switch (event.id) {
    case twatch::app::DisplayMessage::UpdatePowerSummary:
      power_summary_ = event.power_summary;
      power_summary_valid_ = true;
      UpdatePowerLabels();
      break;
    case twatch::app::DisplayMessage::UpdateTimeSummary:
      time_summary_ = event.time_summary;
      time_summary_valid_ = true;
      UpdateTimeLabels();
      break;
    default:
      break;
  }
}

lv_obj_t* WatchfaceScreen::root() const {
  return root_;
}

void WatchfaceScreen::SettingsButtonEventCb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }

  auto* self = static_cast<WatchfaceScreen*>(lv_event_get_user_data(event));
  if (self == nullptr) {
    return;
  }

  if (!self->actions_.post_haptic_request(twatch::app::HapticPattern::TouchClick)) {
    ESP_LOGW(kLogTag,
             "failed to post haptic request: pattern=%u",
             static_cast<unsigned>(twatch::app::HapticPattern::TouchClick));
  }

  if (!self->actions_.post_ui_action(twatch::app::UiAction::OpenSettings)) {
    ESP_LOGW(kLogTag,
             "failed to post ui action: action=%u",
             static_cast<unsigned>(twatch::app::UiAction::OpenSettings));
  }
}

void WatchfaceScreen::UpdateTimeLabels() {
  if (time_label_ == nullptr || subtitle_label_ == nullptr) {
    return;
  }

  if (!time_summary_valid_ || !time_summary_.valid) {
    lv_label_set_text(time_label_, "--:--:--");
    lv_label_set_text(subtitle_label_, "Waiting for RTC time");
    return;
  }

  char time_buffer[16] = {};
  char date_buffer[24] = {};
  std::snprintf(time_buffer,
                sizeof(time_buffer),
                "%02u:%02u:%02u",
                static_cast<unsigned>(time_summary_.hour),
                static_cast<unsigned>(time_summary_.minute),
                static_cast<unsigned>(time_summary_.second));
  std::snprintf(date_buffer,
                sizeof(date_buffer),
                "%04u-%02u-%02u",
                static_cast<unsigned>(time_summary_.year),
                static_cast<unsigned>(time_summary_.month),
                static_cast<unsigned>(time_summary_.day));
  lv_label_set_text(time_label_, time_buffer);
  lv_label_set_text(subtitle_label_, date_buffer);
}

void WatchfaceScreen::UpdatePowerLabels() {
  if (power_label_ == nullptr) {
    return;
  }

  if (!power_summary_valid_) {
    lv_label_set_text(power_label_, "Power status unknown");
    ESP_LOGI(kLogTag, "watchface power text -> Power status unknown");
    return;
  }

  char buffer[96] = {};
  if (!power_summary_.battery_present) {
    if (power_summary_.external_power_present) {
      std::snprintf(buffer, sizeof(buffer), "USB power | no battery");
    } else {
      std::snprintf(buffer, sizeof(buffer), "Battery disconnected");
    }
  } else if (power_summary_.external_power_present) {
    const char* power_text = power_summary_.charging ? "Charging" : "External power";
    std::snprintf(buffer, sizeof(buffer), "%s", power_text);
  } else if (power_summary_.battery_percent >= 0) {
    std::snprintf(buffer, sizeof(buffer), "Battery power | %d%%", static_cast<int>(power_summary_.battery_percent));
  } else {
    std::snprintf(buffer, sizeof(buffer), "Battery power");
  }

  lv_label_set_text(power_label_, buffer);
  ESP_LOGI(kLogTag,
           "watchface power text -> %s [battery=%u external=%u charging=%u done=%u pct=%d]",
           buffer,
           static_cast<unsigned>(power_summary_.battery_present),
           static_cast<unsigned>(power_summary_.external_power_present),
           static_cast<unsigned>(power_summary_.charging),
           static_cast<unsigned>(power_summary_.charge_done),
           static_cast<int>(power_summary_.battery_percent));
}

}  // namespace twatch::app::display
