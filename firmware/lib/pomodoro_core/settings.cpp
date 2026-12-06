#include "settings.h"

#include <string.h>

namespace pomodoro {

namespace {

constexpr int kFocusMin = 5, kFocusMax = 90, kFocusStep = 5;
constexpr int kShortMin = 1, kShortMax = 30, kShortStep = 1;
constexpr int kLongMin = 5, kLongMax = 60, kLongStep = 5;
constexpr int kRoundsMin = 1, kRoundsMax = 8;

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// The config stores seconds; the limits are minutes.
uint32_t stepMinutes(uint32_t seconds, int step, int lo, int hi) {
  return static_cast<uint32_t>(clampInt(static_cast<int>(seconds / 60u) + step, lo, hi)) * 60u;
}

uint32_t clampSeconds(uint32_t seconds, int loMin, int hiMin) {
  const uint32_t lo = static_cast<uint32_t>(loMin) * 60u;
  const uint32_t hi = static_cast<uint32_t>(hiMin) * 60u;
  return seconds < lo ? lo : (seconds > hi ? hi : seconds);
}

}  // namespace

UiAction uiActionFromName(const char* name) {
  struct Entry {
    const char* name;
    UiAction action;
  };
  static const Entry kEntries[] = {
      {"SETTINGS", UiAction::OpenSettings}, {"BACK", UiAction::Back},
      {"STATS", UiAction::OpenStats},
      {"FOCUS_INC", UiAction::FocusInc},    {"FOCUS_DEC", UiAction::FocusDec},
      {"SHORT_INC", UiAction::ShortInc},    {"SHORT_DEC", UiAction::ShortDec},
      {"LONG_INC", UiAction::LongInc},      {"LONG_DEC", UiAction::LongDec},
      {"ROUNDS_INC", UiAction::RoundsInc},  {"ROUNDS_DEC", UiAction::RoundsDec},
      {"AUTO_BREAK_TOGGLE", UiAction::AutoBreakToggle}, {"AUTO_FOCUS_TOGGLE", UiAction::AutoFocusToggle},
  };
  for (const Entry& e : kEntries) {
    if (!strcmp(name, e.name)) return e.action;
  }
  return UiAction::None;
}

Config adjusted(const Config& config, UiAction action) {
  Config c = config;
  switch (action) {
    case UiAction::FocusInc: c.focus = stepMinutes(c.focus, kFocusStep, kFocusMin, kFocusMax); break;
    case UiAction::FocusDec: c.focus = stepMinutes(c.focus, -kFocusStep, kFocusMin, kFocusMax); break;
    case UiAction::ShortInc: c.shortBreak = stepMinutes(c.shortBreak, kShortStep, kShortMin, kShortMax); break;
    case UiAction::ShortDec: c.shortBreak = stepMinutes(c.shortBreak, -kShortStep, kShortMin, kShortMax); break;
    case UiAction::LongInc: c.longBreak = stepMinutes(c.longBreak, kLongStep, kLongMin, kLongMax); break;
    case UiAction::LongDec: c.longBreak = stepMinutes(c.longBreak, -kLongStep, kLongMin, kLongMax); break;
    case UiAction::RoundsInc: c.rounds = static_cast<uint8_t>(clampInt(c.rounds + 1, kRoundsMin, kRoundsMax)); break;
    case UiAction::RoundsDec: c.rounds = static_cast<uint8_t>(clampInt(c.rounds - 1, kRoundsMin, kRoundsMax)); break;
    case UiAction::AutoBreakToggle: c.autoBreak = !c.autoBreak; break;
    case UiAction::AutoFocusToggle: c.autoFocus = !c.autoFocus; break;
    default: break;
  }
  return c;
}

Config sanitized(const Config& config) {
  Config c = config;
  c.focus = clampSeconds(c.focus, kFocusMin, kFocusMax);
  c.shortBreak = clampSeconds(c.shortBreak, kShortMin, kShortMax);
  c.longBreak = clampSeconds(c.longBreak, kLongMin, kLongMax);
  c.rounds = static_cast<uint8_t>(clampInt(c.rounds, kRoundsMin, kRoundsMax));
  return c;
}

}  // namespace pomodoro
