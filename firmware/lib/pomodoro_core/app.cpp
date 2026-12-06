#include "app.h"

#include "clocktext.h"

namespace pomodoro {

namespace {
constexpr Rect kAdjust[4][2] = {
    {{150, 30, 48, 28}, {262, 30, 48, 28}},
    {{150, 62, 48, 28}, {262, 62, 48, 28}},
    {{150, 94, 48, 28}, {262, 94, 48, 28}},
    {{150, 126, 48, 28}, {262, 126, 48, 28}},
};

constexpr Button kSettingsButtons[] = {Button::Back,      Button::FocusDec,  Button::FocusInc, Button::ShortDec,
                                       Button::ShortInc,  Button::LongDec,   Button::LongInc,  Button::RoundsDec,
                                       Button::RoundsInc, Button::AutoBreak, Button::AutoFocus};
constexpr Button kTimerButtons[] = {Button::Reset, Button::Toggle, Button::Skip, Button::Gear, Button::Stats};

UiAction actionFor(Button b) {
  switch (b) {
    case Button::Gear: return UiAction::OpenSettings;
    case Button::Stats: return UiAction::OpenStats;
    case Button::Back: return UiAction::Back;
    case Button::FocusDec: return UiAction::FocusDec;
    case Button::FocusInc: return UiAction::FocusInc;
    case Button::ShortDec: return UiAction::ShortDec;
    case Button::ShortInc: return UiAction::ShortInc;
    case Button::LongDec: return UiAction::LongDec;
    case Button::LongInc: return UiAction::LongInc;
    case Button::RoundsDec: return UiAction::RoundsDec;
    case Button::RoundsInc: return UiAction::RoundsInc;
    case Button::AutoBreak: return UiAction::AutoBreakToggle;
    case Button::AutoFocus: return UiAction::AutoFocusToggle;
    default: return UiAction::None;
  }
}

bool sameTimer(const State& a, const State& b) {
  if (a.phase != b.phase || a.running != b.running || a.round != b.round) return false;
  return a.running ? a.endsAt == b.endsAt : a.remaining == b.remaining;
}

constexpr int64_t kMaxOffSeconds = 24 * 3600;  // a timer that ended longer ago than this is not worth continuing

bool sameConfig(const Config& a, const Config& b) {
  return a.focus == b.focus && a.shortBreak == b.shortBreak && a.longBreak == b.longBreak && a.rounds == b.rounds &&
         a.autoBreak == b.autoBreak && a.autoFocus == b.autoFocus;
}
}  // namespace

Rect buttonRect(Button button) {
  switch (button) {
    case Button::Reset: return kResetRect;
    case Button::Toggle: return kToggleRect;
    case Button::Skip: return kSkipRect;
    case Button::Gear: return kGearRect;
    case Button::Stats: return kStatsRect;
    case Button::Back: return kBackRect;
    case Button::FocusDec: return kAdjust[0][0];
    case Button::FocusInc: return kAdjust[0][1];
    case Button::ShortDec: return kAdjust[1][0];
    case Button::ShortInc: return kAdjust[1][1];
    case Button::LongDec: return kAdjust[2][0];
    case Button::LongInc: return kAdjust[2][1];
    case Button::RoundsDec: return kAdjust[3][0];
    case Button::RoundsInc: return kAdjust[3][1];
    case Button::AutoBreak: return kAutoBreakRect;
    case Button::AutoFocus: return kAutoFocusRect;
    default: return Rect{0, 0, 0, 0};
  }
}

Button hitTest(int x, int y, Screen screen, bool idle) {
  if (screen == Screen::Settings) {
    for (Button b : kSettingsButtons) {
      if (buttonRect(b).contains(x, y)) return b;
    }
    return Button::None;
  }
  if (screen == Screen::Stats) return kBackRect.contains(x, y) ? Button::Back : Button::None;
  for (Button b : kTimerButtons) {
    if ((b == Button::Gear || b == Button::Stats) && !idle) continue;  // hidden while the timer is not IDLE
    if (buttonRect(b).contains(x, y)) return b;
  }
  return Button::None;
}

Tap App::onTouch(int x, int y, uint32_t now) {
  Tap tap;
  const Button button = hitTest(x, y, screen_, state_.phase == Phase::Idle);
  switch (button) {
    case Button::Reset: tap.event = Event::Reset; break;
    case Button::Skip: tap.event = Event::Skip; break;
    case Button::Toggle: tap.event = state_.running ? Event::Pause : Event::Start; break;
    default: tap.action = actionFor(button); break;
  }
  if (tap.event != Event::None) handle(tap.event, now);
  if (tap.action != UiAction::None) handle(tap.action);
  return tap;
}

void App::tick(uint32_t now) { handle(Event::Tick, now); }

void App::handle(Event event, uint32_t now) {
  if (screen_ != Screen::Timer) return;
  const State before = state_;
  state_ = reduce(state_, event, now, config_);
  if (!sameTimer(before, state_)) timerChanged_ = true;
  if (state_.focusDone != seenFocusDone_) {
    const uint32_t added = state_.focusDone - seenFocusDone_;
    seenFocusDone_ = state_.focusDone;
    stats_.record(day_, static_cast<uint16_t>(added));
    statsChanged_ = true;
  }
}

void App::handle(UiAction action) {
  switch (action) {
    case UiAction::OpenSettings:
      if (screen_ == Screen::Timer && state_.phase == Phase::Idle) screen_ = Screen::Settings;
      break;
    case UiAction::OpenStats:
      if (screen_ == Screen::Timer && state_.phase == Phase::Idle) screen_ = Screen::Stats;
      break;
    case UiAction::Back:
      if (screen_ == Screen::Settings) {
        screen_ = Screen::Timer;
        changed_ = !sameConfig(config_, saved_);
      } else if (screen_ == Screen::Stats) {
        screen_ = Screen::Timer;
      }
      break;
    case UiAction::None:
      break;
    default:
      if (screen_ == Screen::Settings) config_ = adjusted(config_, action);
      break;
  }
}

View App::view(uint32_t now) const {
  View v = buildView(state_, now, config_);
  v.screen = screen_;
  strcpy(v.clockText, state_.phase == Phase::Idle ? clock_ : "");
  return v;
}

StatsView App::statsView() const {
  StatsView v;
  v.hasDate = day_ > 0;
  v.today = stats_.today(day_);
  stats_.week(day_, v.week);
  v.lastWeekday = weekdayFromDay(day_);
  // Column 0 is Sunday. weekdayFromDay counts from Monday = 0, so Sunday = 6.
  for (uint16_t& c : v.byWeekday) c = 0;
  for (int i = 0; i < DailyStats::kDays; i++) {
    const int weekday = ((v.lastWeekday - (DailyStats::kDays - 1 - i)) % 7 + 7) % 7;
    v.byWeekday[(weekday + 1) % 7] = v.week[i];
  }
  v.todayColumn = (v.lastWeekday + 1) % 7;
  uint32_t total = 0;
  if (v.hasDate) {
    for (uint16_t c : v.week) total += c;
  } else {
    total = stats_.today(0);  // without a date every pomodoro lands on day 0
  }
  v.total = static_cast<uint16_t>(total > 9999 ? 9999 : total);
  return v;
}

SavedTimer App::snapshot(int64_t nowEpoch, uint32_t nowMs) const {
  SavedTimer s;
  s.phase = state_.phase;
  s.round = state_.round;
  if (state_.phase == Phase::Idle) return s;
  if (!state_.running) {
    s.remainingMs = state_.remaining;
    return s;
  }
  const int32_t left = static_cast<int32_t>(state_.endsAt - nowMs);
  const uint32_t leftMs = left > 0 ? static_cast<uint32_t>(left) : 0;
  if (nowEpoch < kMinValidEpoch) {  // no wall clock: the best we can keep is the time left, paused
    s.remainingMs = leftMs;
    return s;
  }
  s.running = true;
  s.endsAtEpoch = nowEpoch + (static_cast<int64_t>(leftMs) + 500) / 1000;
  return s;
}

bool App::restore(const SavedTimer& saved, int64_t nowEpoch, uint32_t nowMs) {
  if (state_.phase != Phase::Idle || state_.round != 1 || state_.focusDone != 0) return false;
  State s = initialState();
  s.phase = saved.phase;
  s.round = saved.round < 1 ? 1 : saved.round;
  if (s.phase == Phase::Idle) {
    state_ = s;
    return true;
  }
  const uint32_t total = phaseMs(s.phase, config_);
  if (!saved.running) {
    s.remaining = saved.remainingMs < total ? saved.remainingMs : total;
    state_ = s;
    return true;
  }
  if (nowEpoch < kMinValidEpoch) return false;
  const int64_t left = saved.endsAtEpoch - nowEpoch;  // negative: the phase ended while the power was off
  if (left < -kMaxOffSeconds) {
    timerChanged_ = true;  // overwrite the stale save with READY
    return false;
  }
  int64_t leftMs = left * 1000;
  if (leftMs > static_cast<int64_t>(total)) leftMs = total;
  s.running = true;
  s.endsAt = nowMs + static_cast<uint32_t>(static_cast<int32_t>(leftMs));
  state_ = s;
  handle(Event::Tick, nowMs);  // catch up through the phases that ended while off
  return true;
}

bool App::takeTimerChanged() {
  if (!timerChanged_) return false;
  timerChanged_ = false;
  return true;
}

bool App::takeStatsChanged() {
  if (!statsChanged_) return false;
  statsChanged_ = false;
  return true;
}

bool App::takeConfigChanged() {
  if (!changed_) return false;
  changed_ = false;
  saved_ = config_;
  return true;
}

}  // namespace pomodoro
