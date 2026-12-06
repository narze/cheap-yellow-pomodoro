#include "app.h"

namespace pomodoro {

namespace {
constexpr Rect kAdjust[4][2] = {
    {{150, 40, 48, 30}, {262, 40, 48, 30}},
    {{150, 76, 48, 30}, {262, 76, 48, 30}},
    {{150, 112, 48, 30}, {262, 112, 48, 30}},
    {{150, 148, 48, 30}, {262, 148, 48, 30}},
};

constexpr Button kSettingsButtons[] = {Button::Back,      Button::FocusDec,  Button::FocusInc, Button::ShortDec,
                                       Button::ShortInc,  Button::LongDec,   Button::LongInc,  Button::RoundsDec,
                                       Button::RoundsInc};
constexpr Button kTimerButtons[] = {Button::Reset, Button::Toggle, Button::Skip, Button::Gear};

UiAction actionFor(Button b) {
  switch (b) {
    case Button::Gear: return UiAction::OpenSettings;
    case Button::Back: return UiAction::Back;
    case Button::FocusDec: return UiAction::FocusDec;
    case Button::FocusInc: return UiAction::FocusInc;
    case Button::ShortDec: return UiAction::ShortDec;
    case Button::ShortInc: return UiAction::ShortInc;
    case Button::LongDec: return UiAction::LongDec;
    case Button::LongInc: return UiAction::LongInc;
    case Button::RoundsDec: return UiAction::RoundsDec;
    case Button::RoundsInc: return UiAction::RoundsInc;
    default: return UiAction::None;
  }
}

bool sameConfig(const Config& a, const Config& b) {
  return a.focus == b.focus && a.shortBreak == b.shortBreak && a.longBreak == b.longBreak && a.rounds == b.rounds;
}
}  // namespace

Rect buttonRect(Button button) {
  switch (button) {
    case Button::Reset: return kResetRect;
    case Button::Toggle: return kToggleRect;
    case Button::Skip: return kSkipRect;
    case Button::Gear: return kGearRect;
    case Button::Back: return kBackRect;
    case Button::FocusDec: return kAdjust[0][0];
    case Button::FocusInc: return kAdjust[0][1];
    case Button::ShortDec: return kAdjust[1][0];
    case Button::ShortInc: return kAdjust[1][1];
    case Button::LongDec: return kAdjust[2][0];
    case Button::LongInc: return kAdjust[2][1];
    case Button::RoundsDec: return kAdjust[3][0];
    case Button::RoundsInc: return kAdjust[3][1];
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
  for (Button b : kTimerButtons) {
    if (b == Button::Gear && !idle) continue;  // the gear is hidden while the timer is not IDLE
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
  state_ = reduce(state_, event, now, config_);
}

void App::handle(UiAction action) {
  switch (action) {
    case UiAction::OpenSettings:
      if (screen_ == Screen::Timer && state_.phase == Phase::Idle) screen_ = Screen::Settings;
      break;
    case UiAction::Back:
      if (screen_ == Screen::Settings) {
        screen_ = Screen::Timer;
        changed_ = !sameConfig(config_, saved_);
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
  return v;
}

bool App::takeConfigChanged() {
  if (!changed_) return false;
  changed_ = false;
  saved_ = config_;
  return true;
}

}  // namespace pomodoro
