#pragma once
// Settings actions and limits. Mirrors the settings part of web/src/lib/app.ts.
#include "pomodoro.h"

namespace pomodoro {

enum class UiAction : uint8_t {
  None,
  OpenSettings,
  OpenStats,  // firmware only
  Back,
  FocusInc,
  FocusDec,
  ShortInc,
  ShortDec,
  LongInc,
  LongDec,
  RoundsInc,
  RoundsDec,
  AutoBreakToggle,
  AutoFocusToggle,
};

UiAction uiActionFromName(const char* name);

// Applies a +/- action to the config and stops at the limits (focus 5-90, short 1-30, long 5-60, rounds 1-8).
Config adjusted(const Config& config, UiAction action);

// Clamps every field into its limits. Use it on values read from flash.
Config sanitized(const Config& config);

}  // namespace pomodoro
