#include "display/screens/power_menu_screen.h"

#include <esp_log.h>

namespace {

constexpr char kLogTag[] = "app_view";
constexpr int16_t kEdgeSwipeHintHeight = 172;
constexpr int16_t kEdgeSwipeHintTopOffset = 34;

}  // namespace

namespace twatch::app::display {

PowerMenuScreen::PowerMenuScreen(ScreenRuntime& runtime, ScreenActions& actions)
    : Screen(runtime, actions) {}

ScreenId PowerMenuScreen::id() const {
  return ScreenId::PowerMenu;
}

bool PowerMenuScreen::ensure_created() {
  if (root_ != nullptr) {
    return true;
  }

  root_ = lv_obj_create(nullptr);
  if (root_ == nullptr) {
    return false;
  }

  style_screen_black(root_);
  lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

  content_ = lv_obj_create(root_);
  edge_hint_ = lv_obj_create(root_);
  if (content_ == nullptr || edge_hint_ == nullptr) {
    return false;
  }

  lv_obj_set_size(content_, LV_PCT(100), LV_PCT(100));
  lv_obj_align(content_, LV_ALIGN_TOP_LEFT, 0, 0);
  lv_obj_remove_flag(content_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_opa(content_, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(content_, 0, 0);
  lv_obj_set_style_pad_all(content_, 0, 0);

  lv_obj_set_size(edge_hint_, 0, kEdgeSwipeHintHeight);
  lv_obj_align(edge_hint_, LV_ALIGN_TOP_LEFT, 0, kEdgeSwipeHintTopOffset);
  lv_obj_remove_flag(edge_hint_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(edge_hint_, lv_color_hex(0xD8E6FF), 0);
  lv_obj_set_style_bg_opa(edge_hint_, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(edge_hint_, 0, 0);
  lv_obj_set_style_radius(edge_hint_, LV_RADIUS_CIRCLE, 0);
  lv_obj_move_foreground(edge_hint_);

  lv_obj_t* title = lv_label_create(content_);
  lv_obj_t* hint = lv_label_create(content_);
  if (title == nullptr || hint == nullptr) {
    return false;
  }

  lv_label_set_text(title, "Power Menu");
  lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(title, lv_color_hex(0xF5F5F5), 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 28);

  lv_label_set_text(hint, "Touch a button to continue");
  lv_obj_set_style_text_font(hint, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(hint, lv_color_hex(0x8C8C8C), 0);
  lv_obj_align_to(hint, title, LV_ALIGN_OUT_BOTTOM_MID, 0, 8);

  lv_obj_t* button_column = lv_obj_create(content_);
  if (button_column == nullptr) {
    return false;
  }
  lv_obj_set_size(button_column, 190, 126);
  lv_obj_align(button_column, LV_ALIGN_CENTER, 0, 26);
  lv_obj_remove_flag(button_column, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(button_column, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_bg_opa(button_column, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(button_column, 0, 0);
  lv_obj_set_style_pad_all(button_column, 0, 0);
  lv_obj_set_style_pad_gap(button_column, 10, 0);

  if (CreateActionButton(button_column, "Power Off", twatch::app::UiAction::PowerMenuPowerOff, 0x6F1D1B) == nullptr ||
      CreateActionButton(button_column, "Restart", twatch::app::UiAction::PowerMenuRestart, 0x5A401A) == nullptr ||
      CreateActionButton(button_column, "Cancel", twatch::app::UiAction::PowerMenuCancel, 0x1F3C5A) == nullptr) {
    return false;
  }

  return true;
}

void PowerMenuScreen::show(const char*) {
  runtime_.prepare_screen_load(root_);
}

void PowerMenuScreen::hide() {}

void PowerMenuScreen::handle_event(const twatch::app::DisplayEvent&) {}

bool PowerMenuScreen::supports_edge_back() const {
  return true;
}

lv_obj_t* PowerMenuScreen::root() const {
  return root_;
}

lv_obj_t* PowerMenuScreen::edge_back_content_root() const {
  return content_;
}

lv_obj_t* PowerMenuScreen::edge_back_hint_root() const {
  return edge_hint_;
}

void PowerMenuScreen::ButtonEventCb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }

  auto* self = static_cast<PowerMenuScreen*>(lv_event_get_user_data(event));
  if (self == nullptr) {
    return;
  }

  lv_obj_t* button = lv_event_get_target_obj(event);
  if (button == nullptr) {
    return;
  }

  const auto action = static_cast<twatch::app::UiAction>(
      reinterpret_cast<uintptr_t>(lv_obj_get_user_data(button)));

  if (action != twatch::app::UiAction::PowerMenuPowerOff &&
      !self->actions_.post_haptic_request(twatch::app::HapticPattern::TouchClick)) {
    ESP_LOGW(kLogTag,
             "failed to post haptic request: pattern=%u",
             static_cast<unsigned>(twatch::app::HapticPattern::TouchClick));
  }

  if (!self->actions_.post_ui_action(action)) {
    ESP_LOGW(kLogTag, "failed to post ui action: action=%u", static_cast<unsigned>(action));
  }
}

lv_obj_t* PowerMenuScreen::CreateActionButton(lv_obj_t* parent,
                                              const char* text,
                                              twatch::app::UiAction action,
                                              uint32_t background_color) {
  lv_obj_t* button = lv_button_create(parent);
  if (button == nullptr) {
    return nullptr;
  }

  lv_obj_set_size(button, 190, 34);
  lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(button, lv_color_hex(background_color), 0);
  lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(button, 0, 0);
  lv_obj_set_style_radius(button, 10, 0);
  lv_obj_add_event_cb(button, &PowerMenuScreen::ButtonEventCb, LV_EVENT_CLICKED, this);
  lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<uintptr_t>(action)));

  lv_obj_t* label = lv_label_create(button);
  if (label == nullptr) {
    return nullptr;
  }
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
  lv_obj_center(label);
  return button;
}

}  // namespace twatch::app::display
