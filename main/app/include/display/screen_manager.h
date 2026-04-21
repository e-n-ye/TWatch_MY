#pragma once

#include <array>
#include <memory>
#include <vector>

#include "display/screen.h"

namespace twatch::app::display {

class ScreenManager {
 public:
  bool register_screen(std::unique_ptr<Screen> screen);
  bool replace(ScreenId id, const char* reason);
  bool push(ScreenId id, const char* reason);
  bool pop(const char* reason);
  void handle_event(const twatch::app::DisplayEvent& event);
  void update_current();

  Screen* current_screen();
  const Screen* current_screen() const;
  Screen* find(ScreenId id);
  const Screen* find(ScreenId id) const;

 private:
  static constexpr size_t kScreenCount = 4;

  static size_t screen_index(ScreenId id);
  bool activate(ScreenId id, const char* reason, bool replace_stack);

  std::array<std::unique_ptr<Screen>, kScreenCount> screens_ {};
  std::vector<ScreenId> stack_ {};
};

}  // namespace twatch::app::display
