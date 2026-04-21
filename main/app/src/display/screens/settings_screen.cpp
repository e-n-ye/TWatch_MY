#include "display/screens/settings_screen.h"

#include <cstdio>

#include <esp_log.h>

#include "calendar_utils.h"

namespace {

constexpr char kLogTag[] = "app_view";
constexpr int16_t kEdgeSwipeHintHeight = 172;
constexpr int16_t kEdgeSwipeHintTopOffset = 34;

}  // namespace

namespace twatch::app::display {

SettingsScreen::SettingsScreen(ScreenRuntime& runtime, ScreenActions& actions)
    : Screen(runtime, actions) {}

ScreenId SettingsScreen::id() const {
  return ScreenId::Settings;
}

bool SettingsScreen::ensure_created() {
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

  lv_obj_t* card = lv_obj_create(content_);
  if (card == nullptr) {
    return false;
  }
  lv_obj_set_size(card, 216, 196);
  lv_obj_center(card);
  lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(card, lv_color_hex(0x101010), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(card, 1, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(0x2E2E2E), 0);
  lv_obj_set_style_radius(card, 18, 0);
  lv_obj_set_style_pad_all(card, 14, 0);

  lv_obj_t* title = lv_label_create(card);
  field_label_ = lv_label_create(card);
  status_label_ = lv_label_create(card);
  if (title == nullptr || field_label_ == nullptr || status_label_ == nullptr) {
    return false;
  }

  lv_label_set_text(title, "Settings / Time");
  lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(title, lv_color_hex(0xF5F5F5), 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);

  lv_label_set_text(field_label_, "Editing: Year");
  lv_obj_set_style_text_font(field_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(field_label_, lv_color_hex(0xC8D6EA), 0);
  lv_obj_set_style_text_align(field_label_, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(field_label_, 180);
  lv_obj_align_to(field_label_, title, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);

  lv_label_set_text(status_label_, "Tap a field to edit");
  lv_obj_set_style_text_font(status_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(status_label_, lv_color_hex(0x7BA7C7), 0);
  lv_obj_set_style_text_align(status_label_, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(status_label_, 180);
  lv_label_set_long_mode(status_label_, LV_LABEL_LONG_WRAP);

  editor_panel_ = lv_obj_create(card);
  if (editor_panel_ == nullptr) {
    return false;
  }
  lv_obj_set_size(editor_panel_, 184, 82);
  lv_obj_align_to(editor_panel_, field_label_, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
  lv_obj_remove_flag(editor_panel_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(editor_panel_, lv_color_hex(0x151A20), 0);
  lv_obj_set_style_bg_opa(editor_panel_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(editor_panel_, 1, 0);
  lv_obj_set_style_border_color(editor_panel_, lv_color_hex(0x2D3748), 0);
  lv_obj_set_style_radius(editor_panel_, 16, 0);
  lv_obj_set_style_pad_all(editor_panel_, 8, 0);

  lv_obj_t* date_row = lv_obj_create(editor_panel_);
  lv_obj_t* time_row = lv_obj_create(editor_panel_);
  if (date_row == nullptr || time_row == nullptr) {
    return false;
  }

  lv_obj_t* rows[] = {date_row, time_row};
  for (lv_obj_t* row : rows) {
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_gap(row, 6, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  }
  lv_obj_set_size(date_row, 168, 28);
  lv_obj_align(date_row, LV_ALIGN_TOP_MID, 0, 8);
  lv_obj_set_size(time_row, 118, 28);
  lv_obj_align(time_row, LV_ALIGN_BOTTOM_MID, 0, -8);

  const struct {
    EditableTimeField field;
    lv_obj_t* parent;
    lv_coord_t width;
    const char* separator_after;
  } field_specs[] = {
      {EditableTimeField::Year, date_row, 56, "-"},
      {EditableTimeField::Month, date_row, 36, "-"},
      {EditableTimeField::Day, date_row, 36, nullptr},
      {EditableTimeField::Hour, time_row, 42, ":"},
      {EditableTimeField::Minute, time_row, 42, nullptr},
  };

  for (const auto& field_spec : field_specs) {
    const int field_index = EditableTimeFieldIndex(field_spec.field);
    lv_obj_t* field_box = lv_obj_create(field_spec.parent);
    if (field_box == nullptr) {
      return false;
    }

    lv_obj_set_size(field_box, field_spec.width, 28);
    lv_obj_remove_flag(field_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(field_box, 12, 0);
    lv_obj_set_style_bg_color(field_box, lv_color_hex(0x1F2937), 0);
    lv_obj_set_style_bg_opa(field_box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(field_box, 1, 0);
    lv_obj_set_style_border_color(field_box, lv_color_hex(0x334155), 0);
    lv_obj_set_style_pad_all(field_box, 0, 0);
    lv_obj_add_flag(field_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(field_box, &SettingsScreen::FieldEventCb, LV_EVENT_CLICKED, this);
    lv_obj_set_user_data(field_box, reinterpret_cast<void*>(static_cast<uintptr_t>(field_spec.field)));

    lv_obj_t* value_label = lv_label_create(field_box);
    if (value_label == nullptr) {
      return false;
    }
    lv_obj_set_style_text_font(value_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(value_label, lv_color_hex(0xD9E4FF), 0);
    lv_obj_add_flag(value_label, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_center(value_label);

    field_boxes_[field_index] = field_box;
    field_value_labels_[field_index] = value_label;

    if (field_spec.separator_after != nullptr) {
      lv_obj_t* separator = lv_label_create(field_spec.parent);
      if (separator == nullptr) {
        return false;
      }
      lv_label_set_text(separator, field_spec.separator_after);
      lv_obj_set_style_text_font(separator, &lv_font_montserrat_14, 0);
      lv_obj_set_style_text_color(separator, lv_color_hex(0x607089), 0);
    }
  }

  lv_obj_t* button_grid = lv_obj_create(card);
  if (button_grid == nullptr) {
    return false;
  }
  lv_obj_set_size(button_grid, 180, 28);
  lv_obj_align(button_grid, LV_ALIGN_BOTTOM_MID, 0, -8);
  lv_obj_remove_flag(button_grid, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_opa(button_grid, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(button_grid, 0, 0);
  lv_obj_set_style_pad_all(button_grid, 0, 0);
  lv_obj_set_style_pad_gap(button_grid, 6, 0);
  lv_obj_set_flex_flow(button_grid, LV_FLEX_FLOW_ROW_WRAP);

  lv_obj_align_to(status_label_, button_grid, LV_ALIGN_OUT_TOP_MID, 0, -10);

  const struct {
    const char* text;
    SettingsControlAction action;
    uint32_t color;
  } settings_buttons[] = {
      {"Save", SettingsControlAction::Save, 0x14532D},
      {"Cancel", SettingsControlAction::Cancel, 0x6F1D1B},
  };

  for (const auto& button_spec : settings_buttons) {
    lv_obj_t* button = lv_button_create(button_grid);
    if (button == nullptr) {
      return false;
    }
    lv_obj_set_size(button, 86, 28);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(button, lv_color_hex(button_spec.color), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_radius(button, 10, 0);
    lv_obj_add_event_cb(button, &SettingsScreen::ButtonEventCb, LV_EVENT_CLICKED, this);
    lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<uintptr_t>(button_spec.action)));

    lv_obj_t* label = lv_label_create(button);
    if (label == nullptr) {
      return false;
    }
    lv_label_set_text(label, button_spec.text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(label);
  }

  picker_overlay_ = lv_obj_create(root_);
  if (picker_overlay_ == nullptr) {
    return false;
  }
  lv_obj_set_size(picker_overlay_, LV_PCT(100), LV_PCT(100));
  lv_obj_center(picker_overlay_);
  lv_obj_remove_flag(picker_overlay_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(picker_overlay_, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(picker_overlay_, LV_OPA_40, 0);
  lv_obj_set_style_border_width(picker_overlay_, 0, 0);
  lv_obj_set_style_radius(picker_overlay_, 0, 0);
  lv_obj_add_flag(picker_overlay_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(picker_overlay_);

  picker_panel_ = lv_obj_create(picker_overlay_);
  if (picker_panel_ == nullptr) {
    return false;
  }

  picker_title_label_ = lv_label_create(picker_panel_);
  picker_value_roller_ = lv_roller_create(picker_panel_);
  if (picker_title_label_ == nullptr || picker_value_roller_ == nullptr) {
    return false;
  }

  lv_obj_set_size(picker_panel_, 168, 164);
  lv_obj_center(picker_panel_);
  lv_obj_remove_flag(picker_panel_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(picker_panel_, lv_color_hex(0x111827), 0);
  lv_obj_set_style_bg_opa(picker_panel_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(picker_panel_, 1, 0);
  lv_obj_set_style_border_color(picker_panel_, lv_color_hex(0x334155), 0);
  lv_obj_set_style_radius(picker_panel_, 18, 0);
  lv_obj_set_style_pad_all(picker_panel_, 12, 0);

  lv_label_set_text(picker_title_label_, "Edit");
  lv_obj_set_style_text_font(picker_title_label_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(picker_title_label_, lv_color_hex(0xF5F5F5), 0);
  lv_obj_align(picker_title_label_, LV_ALIGN_TOP_MID, 0, 0);

  lv_roller_set_visible_row_count(picker_value_roller_, 3);
  lv_obj_set_size(picker_value_roller_, 112, 78);
  lv_obj_align_to(picker_value_roller_, picker_title_label_, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
  lv_obj_set_style_bg_color(picker_value_roller_, lv_color_hex(0x0F172A), 0);
  lv_obj_set_style_bg_opa(picker_value_roller_, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(picker_value_roller_, 1, 0);
  lv_obj_set_style_border_color(picker_value_roller_, lv_color_hex(0x334155), 0);
  lv_obj_set_style_radius(picker_value_roller_, 14, 0);
  lv_obj_set_style_text_font(picker_value_roller_, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(picker_value_roller_, lv_color_hex(0x8EA0B8), 0);
  lv_obj_set_style_text_align(picker_value_roller_, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_bg_color(picker_value_roller_, lv_color_hex(0xE8F0FF), LV_PART_SELECTED);
  lv_obj_set_style_bg_opa(picker_value_roller_, LV_OPA_COVER, LV_PART_SELECTED);
  lv_obj_set_style_text_color(picker_value_roller_, lv_color_hex(0x0F172A), LV_PART_SELECTED);
  lv_obj_set_style_radius(picker_value_roller_, 10, LV_PART_SELECTED);
  lv_roller_set_options(picker_value_roller_, "2026", LV_ROLLER_MODE_NORMAL);
  lv_obj_add_event_cb(picker_value_roller_,
                      &SettingsScreen::PickerRollerEventCb,
                      LV_EVENT_VALUE_CHANGED,
                      this);

  const struct {
    const char* text;
    SettingsPickerAction action;
    uint32_t color;
    lv_align_t align;
    lv_coord_t x_ofs;
  } picker_buttons[] = {
      {"OK", SettingsPickerAction::Apply, 0x14532D, LV_ALIGN_BOTTOM_LEFT, 6},
      {"Back", SettingsPickerAction::Cancel, 0x334155, LV_ALIGN_BOTTOM_RIGHT, -6},
  };

  for (const auto& button_spec : picker_buttons) {
    lv_obj_t* button = lv_button_create(picker_panel_);
    if (button == nullptr) {
      return false;
    }
    lv_obj_set_size(button, 64, 28);
    lv_obj_align(button, button_spec.align, button_spec.x_ofs, -4);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(button, lv_color_hex(button_spec.color), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_radius(button, 12, 0);
    lv_obj_add_event_cb(button, &SettingsScreen::PickerButtonEventCb, LV_EVENT_CLICKED, this);
    lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<uintptr_t>(button_spec.action)));

    lv_obj_t* label = lv_label_create(button);
    if (label == nullptr) {
      return false;
    }
    lv_label_set_text(label, button_spec.text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(label);
  }

  UpdateLabels();
  return true;
}

void SettingsScreen::show(const char*) {
  InitializeTimeFromSummary();
  HidePicker();
  SelectField(settings_time_.field, "Tap a field to edit");
  runtime_.prepare_screen_load(root_);
}

void SettingsScreen::hide() {
  HidePicker();
}

void SettingsScreen::handle_event(const twatch::app::DisplayEvent& event) {
  switch (event.id) {
    case twatch::app::DisplayMessage::UpdateTimeSummary:
      time_summary_ = event.time_summary;
      time_summary_valid_ = true;
      break;
    case twatch::app::DisplayMessage::RtcSetFailed:
      if (status_label_ != nullptr) {
        lv_label_set_text(status_label_, "Save failed");
      }
      break;
    default:
      break;
  }
}

bool SettingsScreen::supports_edge_back() const {
  return picker_overlay_ == nullptr || lv_obj_has_flag(picker_overlay_, LV_OBJ_FLAG_HIDDEN);
}

lv_obj_t* SettingsScreen::root() const {
  return root_;
}

lv_obj_t* SettingsScreen::edge_back_content_root() const {
  return content_;
}

lv_obj_t* SettingsScreen::edge_back_hint_root() const {
  return edge_hint_;
}

void SettingsScreen::ButtonEventCb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }

  auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(event));
  if (self == nullptr) {
    return;
  }

  lv_obj_t* button = lv_event_get_target_obj(event);
  if (button == nullptr) {
    return;
  }

  if (!self->actions_.post_haptic_request(twatch::app::HapticPattern::TouchClick)) {
    ESP_LOGW(kLogTag,
             "failed to post haptic request: pattern=%u",
             static_cast<unsigned>(twatch::app::HapticPattern::TouchClick));
  }

  const auto action = static_cast<SettingsControlAction>(
      reinterpret_cast<uintptr_t>(lv_obj_get_user_data(button)));
  self->HandleAction(action);
}

void SettingsScreen::FieldEventCb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }

  auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(event));
  if (self == nullptr) {
    return;
  }

  lv_obj_t* field_box = lv_event_get_current_target_obj(event);
  if (field_box == nullptr) {
    return;
  }

  if (!self->actions_.post_haptic_request(twatch::app::HapticPattern::TouchClick)) {
    ESP_LOGW(kLogTag,
             "failed to post haptic request: pattern=%u",
             static_cast<unsigned>(twatch::app::HapticPattern::TouchClick));
  }

  const auto field = static_cast<EditableTimeField>(
      reinterpret_cast<uintptr_t>(lv_obj_get_user_data(field_box)));
  self->ShowPicker(field);
}

void SettingsScreen::PickerButtonEventCb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }

  auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(event));
  if (self == nullptr) {
    return;
  }

  lv_obj_t* button = lv_event_get_target_obj(event);
  if (button == nullptr) {
    return;
  }

  if (!self->actions_.post_haptic_request(twatch::app::HapticPattern::TouchClick)) {
    ESP_LOGW(kLogTag,
             "failed to post haptic request: pattern=%u",
             static_cast<unsigned>(twatch::app::HapticPattern::TouchClick));
  }

  const auto action = static_cast<SettingsPickerAction>(
      reinterpret_cast<uintptr_t>(lv_obj_get_user_data(button)));
  self->HandlePickerAction(action);
}

void SettingsScreen::PickerRollerEventCb(lv_event_t* event) {
  if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED) {
    return;
  }

  auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(event));
  if (self == nullptr || self->suppress_picker_value_haptic_) {
    return;
  }

  if (!self->actions_.post_haptic_request(twatch::app::HapticPattern::TouchClick)) {
    ESP_LOGW(kLogTag,
             "failed to post haptic request: pattern=%u",
             static_cast<unsigned>(twatch::app::HapticPattern::TouchClick));
  }
}

const char* SettingsScreen::EditableTimeFieldName(EditableTimeField field) {
  switch (field) {
    case EditableTimeField::Year:
      return "Year";
    case EditableTimeField::Month:
      return "Month";
    case EditableTimeField::Day:
      return "Day";
    case EditableTimeField::Hour:
      return "Hour";
    case EditableTimeField::Minute:
      return "Minute";
    default:
      return "Unknown";
  }
}

int SettingsScreen::EditableTimeFieldIndex(EditableTimeField field) {
  return static_cast<int>(field);
}

void SettingsScreen::InitializeTimeFromSummary() {
  settings_time_.field = EditableTimeField::Year;
  settings_time_.initialized = true;

  if (time_summary_valid_ && time_summary_.valid) {
    settings_time_.year = time_summary_.year;
    settings_time_.month = time_summary_.month;
    settings_time_.day = time_summary_.day;
    settings_time_.hour = time_summary_.hour;
    settings_time_.minute = time_summary_.minute;
  } else {
    settings_time_.year = twatch::app::kRtcSetYearBase;
    settings_time_.month = 1U;
    settings_time_.day = 1U;
    settings_time_.hour = 0U;
    settings_time_.minute = 0U;
  }

  NormalizeTime();
}

void SettingsScreen::NormalizeTime() {
  if (settings_time_.year < twatch::app::kRtcSetYearBase) {
    settings_time_.year = twatch::app::kRtcSetYearBase;
  } else if (settings_time_.year > twatch::app::kRtcSetYearMax) {
    settings_time_.year = twatch::app::kRtcSetYearMax;
  }

  if (settings_time_.month < 1U) {
    settings_time_.month = 12U;
  } else if (settings_time_.month > 12U) {
    settings_time_.month = 1U;
  }

  const uint8_t max_day = twatch::utils::days_in_month(settings_time_.year, settings_time_.month);
  if (settings_time_.day < 1U) {
    settings_time_.day = max_day;
  } else if (settings_time_.day > max_day) {
    settings_time_.day = max_day;
  }

  if (settings_time_.hour > 23U) {
    settings_time_.hour = 0U;
  }
  if (settings_time_.minute > 59U) {
    settings_time_.minute = 0U;
  }
}

void SettingsScreen::SelectField(EditableTimeField field, const char* status_text) {
  settings_time_.field = field;
  UpdateLabels();
  if (status_label_ != nullptr && status_text != nullptr) {
    lv_label_set_text(status_label_, status_text);
  }
}

uint16_t SettingsScreen::FieldValue(EditableTimeField field) const {
  switch (field) {
    case EditableTimeField::Year:
      return settings_time_.year;
    case EditableTimeField::Month:
      return settings_time_.month;
    case EditableTimeField::Day:
      return settings_time_.day;
    case EditableTimeField::Hour:
      return settings_time_.hour;
    case EditableTimeField::Minute:
      return settings_time_.minute;
  }

  return 0U;
}

void SettingsScreen::SetFieldValue(EditableTimeField field, uint16_t value) {
  switch (field) {
    case EditableTimeField::Year:
      settings_time_.year = value;
      break;
    case EditableTimeField::Month:
      settings_time_.month = static_cast<uint8_t>(value);
      break;
    case EditableTimeField::Day:
      settings_time_.day = static_cast<uint8_t>(value);
      break;
    case EditableTimeField::Hour:
      settings_time_.hour = static_cast<uint8_t>(value);
      break;
    case EditableTimeField::Minute:
      settings_time_.minute = static_cast<uint8_t>(value);
      break;
  }

  NormalizeTime();
}

void SettingsScreen::RefreshPicker() {
  if (picker_value_roller_ == nullptr || picker_title_label_ == nullptr) {
    return;
  }

  char title_buffer[32] = {};
  std::snprintf(title_buffer, sizeof(title_buffer), "Edit %s", EditableTimeFieldName(settings_time_.field));
  lv_label_set_text(picker_title_label_, title_buffer);

  char options_buffer[768] = {};
  size_t offset = 0;
  uint16_t min_value = 1U;
  uint16_t max_value = 1U;
  switch (settings_time_.field) {
    case EditableTimeField::Year:
      min_value = twatch::app::kRtcSetYearBase;
      max_value = twatch::app::kRtcSetYearMax;
      break;
    case EditableTimeField::Month:
      min_value = 1U;
      max_value = 12U;
      break;
    case EditableTimeField::Day:
      min_value = 1U;
      max_value = twatch::utils::days_in_month(settings_time_.year, settings_time_.month);
      break;
    case EditableTimeField::Hour:
      min_value = 0U;
      max_value = 23U;
      break;
    case EditableTimeField::Minute:
      min_value = 0U;
      max_value = 59U;
      break;
  }

  const char* format = settings_time_.field == EditableTimeField::Year ? "%04u" : "%02u";
  for (uint16_t value = min_value; value <= max_value; ++value) {
    const int value_written = std::snprintf(options_buffer + offset,
                                            sizeof(options_buffer) - offset,
                                            format,
                                            static_cast<unsigned>(value));
    if (value_written <= 0) {
      break;
    }
    offset += static_cast<size_t>(value_written);
    if (value != max_value) {
      const int newline_written = std::snprintf(options_buffer + offset,
                                                sizeof(options_buffer) - offset,
                                                "\n");
      if (newline_written <= 0) {
        break;
      }
      offset += static_cast<size_t>(newline_written);
    }
    if (offset >= sizeof(options_buffer) - 8U) {
      break;
    }
  }

  uint16_t selected_value = FieldValue(settings_time_.field);
  if (selected_value < min_value) {
    selected_value = min_value;
  } else if (selected_value > max_value) {
    selected_value = max_value;
  }
  const uint16_t selected_index = static_cast<uint16_t>(selected_value - min_value);

  suppress_picker_value_haptic_ = true;
  lv_roller_set_options(picker_value_roller_, options_buffer, LV_ROLLER_MODE_NORMAL);
  lv_roller_set_selected(picker_value_roller_, selected_index, LV_ANIM_OFF);
  suppress_picker_value_haptic_ = false;
}

void SettingsScreen::ShowPicker(EditableTimeField field) {
  SelectField(field, "Choose value in popup");
  RefreshPicker();
  if (picker_overlay_ != nullptr) {
    lv_obj_clear_flag(picker_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(picker_overlay_);
  }
}

void SettingsScreen::HidePicker() {
  if (picker_overlay_ != nullptr) {
    lv_obj_add_flag(picker_overlay_, LV_OBJ_FLAG_HIDDEN);
  }
}

void SettingsScreen::UpdateLabels() {
  if (field_label_ == nullptr || status_label_ == nullptr) {
    return;
  }

  char field_buffer[32] = {};
  std::snprintf(field_buffer, sizeof(field_buffer), "Editing: %s", EditableTimeFieldName(settings_time_.field));
  lv_label_set_text(field_label_, field_buffer);

  const struct {
    EditableTimeField field;
    uint16_t value;
    const char* format;
  } field_values[] = {
      {EditableTimeField::Year, settings_time_.year, "%04u"},
      {EditableTimeField::Month, settings_time_.month, "%02u"},
      {EditableTimeField::Day, settings_time_.day, "%02u"},
      {EditableTimeField::Hour, settings_time_.hour, "%02u"},
      {EditableTimeField::Minute, settings_time_.minute, "%02u"},
  };

  for (const auto& field_value : field_values) {
    const int field_index = EditableTimeFieldIndex(field_value.field);
    lv_obj_t* field_box = field_boxes_[field_index];
    lv_obj_t* value_label = field_value_labels_[field_index];
    if (field_box == nullptr || value_label == nullptr) {
      continue;
    }

    char value_buffer[8] = {};
    std::snprintf(value_buffer, sizeof(value_buffer), field_value.format, static_cast<unsigned>(field_value.value));
    lv_label_set_text(value_label, value_buffer);

    const bool selected = settings_time_.field == field_value.field;
    lv_obj_set_style_bg_color(field_box, lv_color_hex(selected ? 0xE8F0FF : 0x1F2937), 0);
    lv_obj_set_style_border_color(field_box, lv_color_hex(selected ? 0xF6C453 : 0x334155), 0);
    lv_obj_set_style_border_width(field_box, selected ? 2 : 1, 0);
    lv_obj_set_style_text_color(value_label, lv_color_hex(selected ? 0x0F172A : 0xD9E4FF), 0);
  }
}

void SettingsScreen::HandleAction(SettingsControlAction action) {
  if (!settings_time_.initialized) {
    InitializeTimeFromSummary();
  }

  switch (action) {
    case SettingsControlAction::Save:
      if (!actions_.post_rtc_set_request(settings_time_.year,
                                         settings_time_.month,
                                         settings_time_.day,
                                         settings_time_.hour,
                                         settings_time_.minute)) {
        if (status_label_ != nullptr) {
          lv_label_set_text(status_label_, "Save queue failed");
        }
        ESP_LOGW(kLogTag, "failed to enqueue rtc set request");
        return;
      }
      if (status_label_ != nullptr) {
        lv_label_set_text(status_label_, "Saving...");
      }
      break;
    case SettingsControlAction::Cancel:
      if (!actions_.post_ui_action(twatch::app::UiAction::NavigateBack)) {
        ESP_LOGW(kLogTag,
                 "failed to post ui action: action=%u",
                 static_cast<unsigned>(twatch::app::UiAction::NavigateBack));
      }
      return;
  }

  UpdateLabels();
}

void SettingsScreen::HandlePickerAction(SettingsPickerAction action) {
  if (picker_value_roller_ == nullptr) {
    return;
  }

  switch (action) {
    case SettingsPickerAction::Apply:
    {
      const uint16_t selected_index = static_cast<uint16_t>(lv_roller_get_selected(picker_value_roller_));
      uint16_t selected_value = selected_index;
      switch (settings_time_.field) {
        case EditableTimeField::Year:
          selected_value = static_cast<uint16_t>(twatch::app::kRtcSetYearBase + selected_index);
          break;
        case EditableTimeField::Month:
        case EditableTimeField::Day:
          selected_value = static_cast<uint16_t>(selected_index + 1U);
          break;
        case EditableTimeField::Hour:
        case EditableTimeField::Minute:
          selected_value = selected_index;
          break;
      }

      SetFieldValue(settings_time_.field, selected_value);
      UpdateLabels();
      if (status_label_ != nullptr) {
        lv_label_set_text(status_label_, "Field updated");
      }
      HidePicker();
      break;
    }
    case SettingsPickerAction::Cancel:
      if (status_label_ != nullptr) {
        lv_label_set_text(status_label_, "Edit cancelled");
      }
      HidePicker();
      break;
  }
}

}  // namespace twatch::app::display
