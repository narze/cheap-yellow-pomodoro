#include "pomodoro.h"

#include <string.h>

namespace pomodoro {

State initialState() { return State{}; }

namespace {
// Back to IDLE and round 1, keeping the statistics counter.
State idle(const State& s) {
  State i = initialState();
  i.focusDone = s.focusDone;
  return i;
}
}  // namespace

uint32_t phaseMs(Phase phase, const Config& config) {
  switch (phase) {
    case Phase::ShortBreak: return config.shortBreak * 1000u;
    case Phase::LongBreak: return config.longBreak * 1000u;
    default: return config.focus * 1000u;
  }
}

uint8_t completedRounds(const State& s, const Config& config) {
  switch (s.phase) {
    case Phase::Focus: return static_cast<uint8_t>(s.round - 1);
    case Phase::ShortBreak: return s.round;
    case Phase::LongBreak: return config.rounds;
    default:
      // A rounds setting lowered since the reset: the old rounds no longer fit, so the cycle starts over.
      return s.round > config.rounds ? 0 : static_cast<uint8_t>(s.round - 1);
  }
}

bool reached(uint32_t now, uint32_t deadline) { return static_cast<int32_t>(now - deadline) >= 0; }

namespace {

struct Next {
  Phase phase;
  uint8_t round;
};

Next nextPhase(const State& s, const Config& config) {
  switch (s.phase) {
    case Phase::Focus:
      return {s.round >= config.rounds ? Phase::LongBreak : Phase::ShortBreak, s.round};
    case Phase::ShortBreak:
      return {Phase::Focus, static_cast<uint8_t>(s.round + 1)};
    default:
      return {Phase::Idle, 1};
  }
}

State tick(State s, uint32_t now, const Config& config) {
  while (s.running && reached(now, s.endsAt)) {
    const Next next = nextPhase(s, config);
    if (s.phase == Phase::Focus) s.focusDone++;
    if (next.phase == Phase::Idle) return idle(s);
    const bool autoStart = s.phase == Phase::Focus ? config.autoBreak : config.autoFocus;
    s.phase = next.phase;
    s.round = next.round;
    if (autoStart) {
      s.endsAt += phaseMs(next.phase, config);  // carry the overshoot, no drift
    } else {
      s.running = false;  // wait for START with the full duration
      s.remaining = phaseMs(next.phase, config);
    }
  }
  return s;
}

State skip(State s, uint32_t now, const Config& config) {
  if (s.phase == Phase::Idle) return s;
  const Next next = nextPhase(s, config);
  if (next.phase == Phase::Idle) return idle(s);
  s.phase = next.phase;
  s.round = next.round;
  const uint32_t ms = phaseMs(next.phase, config);
  if (s.running) s.endsAt = now + ms;
  else s.remaining = ms;
  return s;
}

// RESET: stop, but keep the finished rounds. A RESET that finds nothing to stop clears them.
State reset(const State& s, const Config& config) {
  State i = idle(s);
  if (s.phase == Phase::Idle) return i;
  const uint8_t done = completedRounds(s, config);
  i.round = done >= config.rounds ? 1 : static_cast<uint8_t>(done + 1);
  return i;
}

}  // namespace

State reduce(const State& state, Event event, uint32_t now, const Config& config) {
  State s = tick(state, now, config);
  switch (event) {
    case Event::Start:
      if (s.phase == Phase::Idle) {
        s.round = static_cast<uint8_t>(completedRounds(s, config) + 1);  // before the phase changes
        s.phase = Phase::Focus;
        s.running = true;
        s.endsAt = now + phaseMs(Phase::Focus, config);
      } else if (!s.running) {
        s.running = true;
        s.endsAt = now + s.remaining;
      }
      return s;
    case Event::Pause:
      if (s.running) {
        s.running = false;
        s.remaining = s.endsAt - now;
      }
      return s;
    case Event::Reset:
      return reset(s, config);
    case Event::Skip:
      return skip(s, now, config);
    case Event::Tick:
    case Event::None:
      return s;
  }
  return s;
}

const char* phaseName(Phase phase) {
  switch (phase) {
    case Phase::Focus: return "FOCUS";
    case Phase::ShortBreak: return "SHORT_BREAK";
    case Phase::LongBreak: return "LONG_BREAK";
    default: return "IDLE";
  }
}

Event eventFromName(const char* name) {
  if (!strcmp(name, "START")) return Event::Start;
  if (!strcmp(name, "PAUSE")) return Event::Pause;
  if (!strcmp(name, "RESET")) return Event::Reset;
  if (!strcmp(name, "SKIP")) return Event::Skip;
  if (!strcmp(name, "TICK")) return Event::Tick;
  return Event::None;
}

}  // namespace pomodoro
