#pragma once
// Turns raw resistive-touch samples into one tap per touch.
// Poll it every loop (about 100 Hz or faster). A tap fires on release, with the last
// coordinates seen, so the noisy first samples of a press do not matter.
#include <stdint.h>

namespace pomodoro {

class TapDetector {
 public:
  static constexpr uint32_t kReleaseDebounceMs = 40;  // no-touch time before a release counts
  static constexpr uint32_t kMinPressMs = 30;         // shorter touches are noise

  // Returns true once per tap and fills outX/outY.
  bool update(bool pressed, int x, int y, uint32_t now, int& outX, int& outY) {
    if (pressed) {
      if (!down_) {
        down_ = true;
        downAt_ = now;
      }
      lastPressAt_ = now;
      x_ = x;
      y_ = y;
      return false;
    }
    if (!down_ || static_cast<int32_t>(now - lastPressAt_) < static_cast<int32_t>(kReleaseDebounceMs)) return false;
    down_ = false;
    if (static_cast<int32_t>(lastPressAt_ - downAt_) < static_cast<int32_t>(kMinPressMs)) return false;
    outX = x_;
    outY = y_;
    return true;
  }

 private:
  bool down_ = false;
  uint32_t downAt_ = 0;
  uint32_t lastPressAt_ = 0;
  int x_ = 0;
  int y_ = 0;
};

}  // namespace pomodoro
