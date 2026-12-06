#pragma once
// Non-blocking beep timing. The shell asks frequency(now) each loop and drives the speaker with it.
#include <stdint.h>

#include "pomodoro.h"

namespace pomodoro {

constexpr uint16_t kClickHz = 2400;
constexpr uint32_t kClickMs = 30;

// A tap that hit a button makes a click. A miss stays silent.
inline bool wantsClick(Event event) { return event != Event::None && event != Event::Tick; }

class Beeper {
 public:
  void play(uint16_t hz, uint32_t ms, uint32_t now) {
    hz_ = hz;
    ms_ = ms;
    startedAt_ = now;
  }

  // Frequency to output now, 0 for silence.
  uint16_t frequency(uint32_t now) const {
    if (hz_ == 0) return 0;
    return static_cast<int32_t>(now - startedAt_) < static_cast<int32_t>(ms_) ? hz_ : 0;
  }

 private:
  uint16_t hz_ = 0;
  uint32_t ms_ = 0;
  uint32_t startedAt_ = 0;
};

}  // namespace pomodoro
