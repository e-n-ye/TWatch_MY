#include "display/screen_manager.h"

namespace twatch::app::display {

bool ScreenManager::register_screen(std::unique_ptr<Screen> screen) {
  if (screen == nullptr) {
    return false;
  }

  const size_t index = screen_index(screen->id());
  if (index >= screens_.size() || screens_[index] != nullptr) {
    return false;
  }

  screens_[index] = std::move(screen);
  return true;
}

bool ScreenManager::replace(ScreenId id, const char* reason) {
  return activate(id, reason, true);
}

bool ScreenManager::push(ScreenId id, const char* reason) {
  return activate(id, reason, false);
}

bool ScreenManager::pop(const char* reason) {
  if (stack_.size() <= 1U) {
    return false;
  }

  Screen* current = current_screen();
  if (current != nullptr) {
    current->hide();
  }

  stack_.pop_back();
  Screen* next = current_screen();
  if (next == nullptr || !next->ensure_created()) {
    return false;
  }

  next->show(reason);
  return true;
}

void ScreenManager::handle_event(const twatch::app::DisplayEvent& event) {
  for (auto& screen : screens_) {
    if (screen != nullptr) {
      screen->handle_event(event);
    }
  }
}

void ScreenManager::update_current() {
  Screen* current = current_screen();
  if (current != nullptr) {
    current->update();
  }
}

Screen* ScreenManager::current_screen() {
  if (stack_.empty()) {
    return nullptr;
  }
  return find(stack_.back());
}

const Screen* ScreenManager::current_screen() const {
  if (stack_.empty()) {
    return nullptr;
  }
  return find(stack_.back());
}

Screen* ScreenManager::find(ScreenId id) {
  const size_t index = screen_index(id);
  if (index >= screens_.size()) {
    return nullptr;
  }
  return screens_[index].get();
}

const Screen* ScreenManager::find(ScreenId id) const {
  const size_t index = screen_index(id);
  if (index >= screens_.size()) {
    return nullptr;
  }
  return screens_[index].get();
}

size_t ScreenManager::screen_index(ScreenId id) {
  return static_cast<size_t>(id);
}

bool ScreenManager::activate(ScreenId id, const char* reason, bool replace_stack) {
  Screen* next = find(id);
  if (next == nullptr || !next->ensure_created()) {
    return false;
  }

  Screen* current = current_screen();
  if (current != nullptr) {
    current->hide();
  }

  if (stack_.empty()) {
    stack_.push_back(id);
  } else if (replace_stack) {
    stack_.back() = id;
  } else {
    stack_.push_back(id);
  }

  next->show(reason);
  return true;
}

}  // namespace twatch::app::display
