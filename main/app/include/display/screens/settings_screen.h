#pragma once

#include <lvgl.h>

#include "display/screen.h"

namespace twatch::app::display {

class SettingsScreen : public Screen {
 public:
  SettingsScreen(ScreenRuntime& runtime, ScreenActions& actions);

  ScreenId id() const override;
  bool ensure_created() override;
  void show(const char* reason) override;
  void hide() override;
  void handle_event(const twatch::app::DisplayEvent& event) override;
  bool supports_edge_back() const override;
  lv_obj_t* root() const override;
  lv_obj_t* edge_back_content_root() const override;
  lv_obj_t* edge_back_hint_root() const override;

 private:
  enum class SettingsControlAction : uint8_t {
    Save = 0,
    Cancel = 1,
  };

  enum class SettingsPickerAction : uint8_t {
    Apply = 0,
    Cancel = 1,
  };

  enum class EditableTimeField : uint8_t {
    Year = 0,
    Month = 1,
    Day = 2,
    Hour = 3,
    Minute = 4,
  };

  struct EditableTimeState {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    EditableTimeField field;
    bool initialized;
  };

  static constexpr int kSettingsFieldCount = 5;

  static void ButtonEventCb(lv_event_t* event);
  static void FieldEventCb(lv_event_t* event);
  static void PickerButtonEventCb(lv_event_t* event);
  static void PickerRollerEventCb(lv_event_t* event);

  static const char* EditableTimeFieldName(EditableTimeField field);
  static int EditableTimeFieldIndex(EditableTimeField field);

  void InitializeTimeFromSummary();
  void NormalizeTime();
  void SelectField(EditableTimeField field, const char* status_text = nullptr);
  uint16_t FieldValue(EditableTimeField field) const;
  void SetFieldValue(EditableTimeField field, uint16_t value);
  void RefreshPicker();
  void ShowPicker(EditableTimeField field);
  void HidePicker();
  void UpdateLabels();
  void HandleAction(SettingsControlAction action);
  void HandlePickerAction(SettingsPickerAction action);

  lv_obj_t* root_ = nullptr;
  lv_obj_t* content_ = nullptr;
  lv_obj_t* edge_hint_ = nullptr;
  lv_obj_t* editor_panel_ = nullptr;
  lv_obj_t* field_boxes_[kSettingsFieldCount] {};
  lv_obj_t* field_value_labels_[kSettingsFieldCount] {};
  lv_obj_t* field_label_ = nullptr;
  lv_obj_t* status_label_ = nullptr;
  lv_obj_t* picker_overlay_ = nullptr;
  lv_obj_t* picker_panel_ = nullptr;
  lv_obj_t* picker_title_label_ = nullptr;
  lv_obj_t* picker_value_roller_ = nullptr;
  bool suppress_picker_value_haptic_ = false;
  bool time_summary_valid_ = false;
  twatch::app::DisplayTimeSummary time_summary_ {};
  EditableTimeState settings_time_ {2026U, 1U, 1U, 0U, 0U, EditableTimeField::Year, false};
};

}  // namespace twatch::app::display
