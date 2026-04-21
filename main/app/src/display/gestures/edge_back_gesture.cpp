#include "display/gestures/edge_back_gesture.h"

#include <esp_log.h>

namespace {

constexpr char kLogTag[] = "app_view";
constexpr int16_t kEdgeSwipeStartMaxX = 24;
constexpr int16_t kEdgeSwipeCommitDx = 56;
constexpr int16_t kEdgeSwipeCancelDx = -18;
constexpr int16_t kEdgeSwipeMaxDy = 120;
constexpr int16_t kEdgeSwipeVisualMaxDx = 84;
constexpr int16_t kEdgeSwipeVisualContentShift = 22;
constexpr int16_t kEdgeSwipeVisualHintWidth = 28;

int16_t absolute_delta(int16_t value) {
  return value >= 0 ? value : static_cast<int16_t>(-value);
}

}  // namespace

namespace twatch::app::display {

void EdgeBackGesture::reset() {
  clear_visuals(active_screen_);
  active_screen_ = nullptr;
  candidate_ = false;
  triggered_ = false;
  commit_ready_ = false;
  start_ = {0, 0};
  last_point_ = {0, 0};
}

bool EdgeBackGesture::handle(Screen* screen,
                             const lv_point_t& point,
                             bool pressed,
                             bool touch_tracking_active) {
  if (screen != active_screen_ && active_screen_ != nullptr) {
    reset();
  }

  if (screen == nullptr || !screen->supports_edge_back()) {
    reset();
    return false;
  }

  if (!touch_tracking_active) {
    reset();
    active_screen_ = screen;
    if (pressed && point.x <= kEdgeSwipeStartMaxX) {
      candidate_ = true;
      start_ = point;
      last_point_ = point;
    }
  }

  if (!pressed) {
    const bool consumed = candidate_ || triggered_ || commit_ready_;
    const bool should_commit = commit_ready_;
    const lv_point_t start_point = start_;
    const lv_point_t last_point = last_point_;
    const int16_t dx = static_cast<int16_t>(last_point.x - start_.x);
    const int16_t dy = absolute_delta(static_cast<int16_t>(last_point.y - start_.y));
    reset();

    if (should_commit) {
      if (!actions_.post_haptic_request(twatch::app::HapticPattern::SwipeBack)) {
        ESP_LOGW(kLogTag,
                 "failed to post haptic request: pattern=%u",
                 static_cast<unsigned>(twatch::app::HapticPattern::SwipeBack));
      }

      if (!actions_.post_ui_action(twatch::app::UiAction::NavigateBack)) {
        ESP_LOGW(kLogTag,
                 "failed to post ui action: action=%u",
                 static_cast<unsigned>(twatch::app::UiAction::NavigateBack));
      } else {
        ESP_LOGI(kLogTag,
                 "edge swipe back commit: start=(%d,%d) end=(%d,%d) dx=%d dy=%d",
                 start_point.x,
                 start_point.y,
                 last_point.x,
                 last_point.y,
                 dx,
                 dy);
      }
    }

    return consumed;
  }

  if (!candidate_) {
    return false;
  }

  last_point_ = point;
  const int16_t dx = static_cast<int16_t>(point.x - start_.x);
  const int16_t dy = absolute_delta(static_cast<int16_t>(point.y - start_.y));

  if (dx <= kEdgeSwipeCancelDx) {
    reset();
    return true;
  }

  commit_ready_ = dx >= kEdgeSwipeCommitDx && dy <= kEdgeSwipeMaxDy && (dx * 2) >= dy;
  triggered_ = commit_ready_;
  update_visuals(screen, dx);
  return true;
}

void EdgeBackGesture::update_visuals(Screen* screen, int16_t dx) {
  if (screen == nullptr) {
    return;
  }

  lv_obj_t* content_root = screen->edge_back_content_root();
  lv_obj_t* hint_root = screen->edge_back_hint_root();
  if (content_root == nullptr || hint_root == nullptr) {
    return;
  }

  if (dx < 0) {
    dx = 0;
  }
  if (dx > kEdgeSwipeVisualMaxDx) {
    dx = kEdgeSwipeVisualMaxDx;
  }

  const int16_t content_shift =
      static_cast<int16_t>((dx * kEdgeSwipeVisualContentShift) / kEdgeSwipeVisualMaxDx);
  const int16_t hint_width =
      static_cast<int16_t>((dx * kEdgeSwipeVisualHintWidth) / kEdgeSwipeVisualMaxDx);
  const lv_opa_t hint_opa = static_cast<lv_opa_t>((dx * LV_OPA_60) / kEdgeSwipeVisualMaxDx);

  lv_obj_set_style_translate_x(content_root, content_shift, 0);
  lv_obj_set_width(hint_root, hint_width);
  lv_obj_set_style_bg_opa(hint_root, hint_opa, 0);
}

void EdgeBackGesture::clear_visuals(Screen* screen) {
  if (screen == nullptr) {
    return;
  }

  lv_obj_t* content_root = screen->edge_back_content_root();
  lv_obj_t* hint_root = screen->edge_back_hint_root();
  if (content_root == nullptr || hint_root == nullptr) {
    return;
  }

  lv_obj_set_style_translate_x(content_root, 0, 0);
  lv_obj_set_width(hint_root, 0);
  lv_obj_set_style_bg_opa(hint_root, LV_OPA_TRANSP, 0);
}

}  // namespace twatch::app::display
