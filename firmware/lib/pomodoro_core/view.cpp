#include "view.h"

namespace pomodoro {

void formatTime(uint32_t ms, char out[6]) {
  uint32_t total = ms / 1000u + (ms % 1000u ? 1u : 0u);
  uint32_t minutes = total / 60u;
  uint32_t seconds = total % 60u;
  if (minutes > 99u) {
    minutes = 99u;
    seconds = 59u;
  }
  out[0] = static_cast<char>('0' + minutes / 10u);
  out[1] = static_cast<char>('0' + minutes % 10u);
  out[2] = ':';
  out[3] = static_cast<char>('0' + seconds / 10u);
  out[4] = static_cast<char>('0' + seconds % 10u);
  out[5] = '\0';
}

namespace {

const char* labelFor(Phase phase) {
  switch (phase) {
    case Phase::Focus: return "FOCUS";
    case Phase::ShortBreak: return "SHORT BREAK";
    case Phase::LongBreak: return "LONG BREAK";
    default: return "READY";
  }
}

}  // namespace

View buildView(const State& state, uint32_t now, const Config& config) {
  View v;
  v.phase = state.phase;
  v.running = state.running;
  v.round = state.round;
  v.completed = completedRounds(state, config);
  v.totalMs = phaseMs(state.phase, config);
  if (state.phase == Phase::Idle) v.remainingMs = v.totalMs;
  else if (state.running) v.remainingMs = reached(now, state.endsAt) ? 0u : state.endsAt - now;
  else v.remainingMs = state.remaining;
  formatTime(v.remainingMs, v.timeText);
  v.label = labelFor(state.phase);
  // A paused phase that has not started yet (full duration left) says START, one that was paused says RESUME.
  v.toggleLabel = state.running ? "PAUSE" : (state.phase == Phase::Idle || state.remaining == v.totalMs ? "START" : "RESUME");
  v.led = state.phase == Phase::Idle ? Led::Off : (state.phase == Phase::Focus ? Led::Red : Led::Green);
  v.pomodoros = state.focusDone;
  v.screen = Screen::Timer;
  v.focusMin = static_cast<uint8_t>((config.focus + 30u) / 60u);
  v.shortMin = static_cast<uint8_t>((config.shortBreak + 30u) / 60u);
  v.longMin = static_cast<uint8_t>((config.longBreak + 30u) / 60u);
  v.roundsTotal = config.rounds;
  v.autoBreak = config.autoBreak;
  v.autoFocus = config.autoFocus;
  return v;
}

const char* screenName(Screen screen) {
  switch (screen) {
    case Screen::Settings: return "settings";
    case Screen::Stats: return "stats";
    default: return "timer";
  }
}

const char* ledName(Led led) {
  switch (led) {
    case Led::Red: return "red";
    case Led::Green: return "green";
    default: return "off";
  }
}

}  // namespace pomodoro
