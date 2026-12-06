#pragma once
// Pure Pomodoro state machine. No Arduino dependency, so it runs on the host in tests.
// Mirrors web/src/lib/pomodoro.ts. Behavior contract: shared/SPEC.md.
// Times are uint32 ms like millis(); comparisons are safe across the 49-day wrap.
#include <stdint.h>

namespace pomodoro {

enum class Phase : uint8_t { Idle, Focus, ShortBreak, LongBreak };
enum class Event : uint8_t { None, Start, Pause, Reset, Skip, Tick };

struct Config {
  uint32_t focus = 1500;      // seconds
  uint32_t shortBreak = 300;  // seconds
  uint32_t longBreak = 900;   // seconds
  uint8_t rounds = 4;
  bool autoBreak = true;  // a break starts by itself when its focus phase ends; otherwise it waits for START
  bool autoFocus = true;  // the next focus starts by itself when a short break ends; otherwise it waits for START
};

struct State {
  Phase phase = Phase::Idle;
  bool running = false;
  uint8_t round = 1;
  uint32_t endsAt = 0;     // valid while running
  uint32_t remaining = 0;  // valid while paused
  uint32_t focusDone = 0;  // focus phases that ended by themselves; survives RESET and the end of the cycle
};

State initialState();
State reduce(const State& state, Event event, uint32_t now, const Config& config);

uint32_t phaseMs(Phase phase, const Config& config);
// Rounds finished so far. In IDLE `round` is the next round to play, so this is round - 1.
uint8_t completedRounds(const State& state, const Config& config);
// True when `now` is at or after `deadline`, even across a millis() wrap.
bool reached(uint32_t now, uint32_t deadline);

const char* phaseName(Phase phase);
Event eventFromName(const char* name);

}  // namespace pomodoro
