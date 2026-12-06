#pragma once
// The whole app minus hardware: touch in, view and LED out.
// The Arduino shell feeds taps and millis() in, draws the View, and saves the config when asked.
// Screen geometry mirrors shared/layout.json (a test checks this).
#include <string.h>

#include "settings.h"
#include "stats.h"
#include "timersave.h"
#include "view.h"

namespace pomodoro {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Ring {
  int cx, cy, r, stroke;
};

constexpr int kScreenW = 320;
constexpr int kScreenH = 240;
constexpr Ring kRing{160, 98, 66, 8};
constexpr Rect kResetRect{10, 190, 90, 40};
constexpr Rect kToggleRect{110, 190, 100, 40};
constexpr Rect kSkipRect{220, 190, 90, 40};
constexpr Rect kGearRect{262, 2, 52, 28};
constexpr Rect kBackRect{110, 190, 100, 40};
constexpr Rect kStatsRect{6, 2, 52, 28};
constexpr Rect kAutoBreakRect{104, 158, 100, 28};
constexpr Rect kAutoFocusRect{212, 158, 98, 28};

enum class Button : uint8_t {
  None,
  Reset,
  Toggle,
  Skip,
  Gear,
  Stats,
  Back,
  FocusDec,
  FocusInc,
  ShortDec,
  ShortInc,
  LongDec,
  LongInc,
  RoundsDec,
  RoundsInc,
  AutoBreak,
  AutoFocus,
};

Rect buttonRect(Button button);
// `idle` is true when the timer phase is IDLE (the gear is only visible then).
Button hitTest(int x, int y, Screen screen, bool idle);

// What one tap did: a timer event, a settings action, or neither.
struct Tap {
  Event event = Event::None;
  UiAction action = UiAction::None;
};

// What the stats screen shows.
struct StatsView {
  bool hasDate;       // false until the shell knows the date: only `total` is meaningful then
  uint16_t today;
  uint16_t total;     // everything in the 7-day store (the only number without a date)
  uint16_t week[DailyStats::kDays];  // day-6 ... today
  int lastWeekday;    // weekday of week[6], 0 = Monday
  uint16_t byWeekday[7];  // the same 7 days, one column per weekday, Sunday first
  int todayColumn;        // column of today in byWeekday
};

class App {
 public:
  explicit App(const Config& config = Config{}) : config_(config), saved_(config) {}

  Tap onTouch(int x, int y, uint32_t now);
  void tick(uint32_t now);
  void handle(Event event, uint32_t now);
  void handle(UiAction action);

  View view(uint32_t now) const;
  const State& state() const { return state_; }
  const Config& config() const { return config_; }
  Screen screen() const { return screen_; }

  // Day number for the stats (see dayFromEpoch). The shell calls this when it knows the date.
  void setDay(uint32_t day) { day_ = day; }
  uint32_t day() const { return day_; }
  // Local time "HH:MM" for the idle clock (see formatClock). Empty when the clock is unknown.
  void setClockText(const char* text) {
    strncpy(clock_, text, sizeof(clock_) - 1);
    clock_[sizeof(clock_) - 1] = '\0';
  }
  const DailyStats& stats() const { return stats_; }
  StatsView statsView() const;
  bool loadStats(const uint8_t* data, size_t len) { return stats_.fromBytes(data, len); }
  // True once after a pomodoro was added to the stats. The shell then writes them to flash.
  bool takeStatsChanged();

  // The timer as a flash blob (see timersave.h). `nowEpoch` is the wall clock in seconds, 0 when unknown.
  SavedTimer snapshot(int64_t nowEpoch, uint32_t nowMs) const;
  // Continue a saved timer after boot. Works on a fresh app only. False when it did nothing: the app was
  // already used, the save is too old, or a running save needs the wall clock which is still unknown (retry later).
  bool restore(const SavedTimer& saved, int64_t nowEpoch, uint32_t nowMs);
  // True once after the timer (phase, running, round or end) changed. The shell then saves the timer to flash.
  bool takeTimerChanged();

  // True once after BACK when the config differs from the last saved one. The shell then writes it to flash.
  bool takeConfigChanged();

 private:
  Config config_;
  Config saved_;
  bool changed_ = false;
  bool statsChanged_ = false;
  bool timerChanged_ = false;
  uint32_t day_ = 0;
  char clock_[6] = "";
  uint32_t seenFocusDone_ = 0;
  DailyStats stats_;
  Screen screen_ = Screen::Timer;
  State state_ = initialState();
};

}  // namespace pomodoro
