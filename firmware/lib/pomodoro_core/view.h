#pragma once
// Derives what the screen shows from the state. Mirrors web/src/lib/view.ts.
#include "pomodoro.h"

namespace pomodoro {

enum class Led : uint8_t { Off, Red, Green };

struct View {
  Phase phase;
  bool running;
  uint8_t round;
  uint8_t completed;
  uint32_t remainingMs;
  uint32_t totalMs;
  char timeText[6];  // "MM:SS" + NUL
  const char* label;
  const char* toggleLabel;  // "START", "PAUSE" or "RESUME"
  Led led;
};

// Writes ceil(ms / 1000) seconds as "MM:SS". Minutes above 99 are clamped to 99.
void formatTime(uint32_t ms, char out[6]);
View buildView(const State& state, uint32_t now, const Config& config);
const char* ledName(Led led);

}  // namespace pomodoro
