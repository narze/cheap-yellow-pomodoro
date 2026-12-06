#include "app.h"

namespace pomodoro {

Button hitTest(int x, int y) {
  if (kResetRect.contains(x, y)) return Button::Reset;
  if (kToggleRect.contains(x, y)) return Button::Toggle;
  if (kSkipRect.contains(x, y)) return Button::Skip;
  return Button::None;
}

Event App::onTouch(int x, int y, uint32_t now) {
  Event event = Event::None;
  switch (hitTest(x, y)) {
    case Button::Reset: event = Event::Reset; break;
    case Button::Skip: event = Event::Skip; break;
    case Button::Toggle: event = state_.running ? Event::Pause : Event::Start; break;
    case Button::None: break;
  }
  if (event != Event::None) state_ = reduce(state_, event, now, config_);
  return event;
}

void App::tick(uint32_t now) { state_ = reduce(state_, Event::Tick, now, config_); }

}  // namespace pomodoro
