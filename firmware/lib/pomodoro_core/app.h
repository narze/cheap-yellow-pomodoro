#pragma once
// The whole app minus hardware: touch in, view and LED out.
// The Arduino shell (Phase 0/1) feeds taps and millis() in, and draws the View.
// Screen geometry mirrors shared/layout.json (a test checks this).
#include "view.h"

namespace pomodoro {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Ring {
  int cx, cy, r, stroke;
};

constexpr int kScreenW = 320;
constexpr int kScreenH = 240;
constexpr Ring kRing{160, 98, 66, 8};
constexpr Rect kResetRect{10, 190, 90, 40};
constexpr Rect kToggleRect{110, 190, 100, 40};
constexpr Rect kSkipRect{220, 190, 90, 40};

enum class Button : uint8_t { None, Reset, Toggle, Skip };

Button hitTest(int x, int y);

class App {
 public:
  explicit App(const Config& config = Config{}) : config_(config) {}

  // One tap (a touch press, already debounced). Returns the event sent to the core.
  Event onTouch(int x, int y, uint32_t now);
  void tick(uint32_t now);

  View view(uint32_t now) const { return buildView(state_, now, config_); }
  const State& state() const { return state_; }
  const Config& config() const { return config_; }

 private:
  Config config_;
  State state_ = initialState();
};

}  // namespace pomodoro
