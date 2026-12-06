#pragma once
// Derives what the screen shows from the state. Mirrors web/src/lib/view.ts.
#include "pomodoro.h"

namespace pomodoro {

enum class Led : uint8_t { Off, Red, Green };
enum class Screen : uint8_t { Timer, Settings, Stats };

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
  uint32_t pomodoros;  // focus phases that ended by themselves since boot
  Screen screen;      // set by App; buildView leaves it as Timer
  uint8_t focusMin;   // config, in minutes
  uint8_t shortMin;
  uint8_t longMin;
  uint8_t roundsTotal;
  bool autoBreak;     // config: a break starts by itself
  bool autoFocus;     // config: the next focus starts by itself
  char clockText[6];  // "HH:MM" for the idle clock, empty when hidden or unknown. Set by App.
};

// Writes ceil(ms / 1000) seconds as "MM:SS". Minutes above 99 are clamped to 99.
void formatTime(uint32_t ms, char out[6]);
View buildView(const State& state, uint32_t now, const Config& config);
const char* ledName(Led led);
const char* screenName(Screen screen);

}  // namespace pomodoro
