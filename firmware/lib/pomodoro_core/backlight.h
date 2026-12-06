#pragma once
// Backlight policy: follows the room light, dims when nobody touches, turns off when idle.
// Pure logic (no Arduino), so it runs in native tests. The shell maps level() 0-255 to PWM.
#include <stdint.h>

namespace pomodoro {

class Backlight {
 public:
  struct Params {
    uint32_t dimAfterMs = 30000;    // no touch for this long: dim
    uint32_t sleepAfterMs = 120000; // no touch for this long and the timer is not running: off
    uint8_t dimLevel = 20;
    uint8_t minLevel = 40;          // level in the darkest room
    uint8_t maxLevel = 255;         // level in the brightest room
    int ldrBright = 300;            // raw ADC reading in a bright room
    int ldrDark = 3000;             // raw ADC reading in a dark room (may be below ldrBright)
  };

  Backlight() = default;
  explicit Backlight(const Params& params) : p_(params) {}

  void touch(uint32_t now) { lastTouch_ = now; }

  // Call at a steady rate (about 10 Hz). The first sample is used as is; later ones are smoothed.
  void sampleLdr(int raw) {
    if (!seeded_) {
      smoothed_ = raw;
      seeded_ = true;
      return;
    }
    const int diff = raw - smoothed_;
    int step = diff / 8;
    if (step == 0 && diff != 0) step = diff > 0 ? 1 : -1;  // always reach the target
    smoothed_ += step;
  }

  // 0-255. 0 means off.
  uint8_t level(uint32_t now, bool timerRunning) const {
    const uint32_t quiet = now - lastTouch_;  // unsigned: safe across the wrap
    if (quiet >= p_.sleepAfterMs && !timerRunning) return 0;
    const uint8_t ambient = ambientLevel();
    if (quiet >= p_.dimAfterMs) return ambient < p_.dimLevel ? ambient : p_.dimLevel;
    return ambient;
  }

  bool asleep(uint32_t now, bool timerRunning) const { return level(now, timerRunning) == 0; }

 private:
  uint8_t ambientLevel() const {
    if (!seeded_) return p_.maxLevel;
    const int span = p_.ldrDark - p_.ldrBright;
    if (span == 0) return p_.maxLevel;
    long pos = static_cast<long>(smoothed_ - p_.ldrBright) * 1000L / span;  // 0 = bright, 1000 = dark
    if (pos < 0) pos = 0;
    if (pos > 1000) pos = 1000;
    const long level = p_.maxLevel + (static_cast<long>(p_.minLevel) - p_.maxLevel) * pos / 1000L;
    return static_cast<uint8_t>(level);
  }

  Params p_;
  uint32_t lastTouch_ = 0;
  int smoothed_ = 0;
  bool seeded_ = false;
};

}  // namespace pomodoro
