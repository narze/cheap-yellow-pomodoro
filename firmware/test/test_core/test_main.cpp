// Firmware-only checks that the shared scenarios cannot express.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"
#include "view.h"

using namespace pomodoro;

namespace {
const Config kCfg{3, 1, 2, 2};
}

TEST_CASE("millis() wraparound does not break phase changes") {
  const uint32_t start = 0xFFFFFFFFu - 1000u;  // 1 s before the 49-day wrap
  State s = reduce(initialState(), Event::Start, start, kCfg);
  CHECK(s.endsAt == start + 3000u);

  s = reduce(s, Event::Tick, start + 2999u, kCfg);
  CHECK(s.phase == Phase::Focus);

  s = reduce(s, Event::Tick, start + 3500u, kCfg);
  CHECK(s.phase == Phase::ShortBreak);
  CHECK(s.endsAt == start + 4000u);
  CHECK(buildView(s, start + 3500u, kCfg).remainingMs == 500u);
}

TEST_CASE("pause and resume work across the wrap") {
  const uint32_t start = 0xFFFFFFFFu - 500u;
  State s = reduce(initialState(), Event::Start, start, kCfg);
  s = reduce(s, Event::Pause, start + 1000u, kCfg);
  CHECK(s.remaining == 2000u);
  s = reduce(s, Event::Start, start + 9000u, kCfg);
  CHECK(s.endsAt == start + 11000u);
}

TEST_CASE("start twice keeps the original end time") {
  State s = reduce(initialState(), Event::Start, 0, kCfg);
  s = reduce(s, Event::Start, 1000, kCfg);
  CHECK(s.endsAt == 3000u);
}

TEST_CASE("pause and tick in IDLE change nothing") {
  const State idle = initialState();
  CHECK(reduce(idle, Event::Pause, 5, kCfg).phase == Phase::Idle);
  const State after = reduce(idle, Event::Tick, 99999, kCfg);
  CHECK(after.phase == Phase::Idle);
  CHECK_FALSE(after.running);
}

TEST_CASE("timeText rounds up and stays MM:SS") {
  struct Row { uint32_t ms; const char* text; };
  const Row rows[] = {{0, "00:00"}, {1, "00:01"}, {999, "00:01"}, {1000, "00:01"}, {1001, "00:02"},
                      {59000, "00:59"}, {60000, "01:00"}, {1500000, "25:00"}, {1499750, "25:00"}, {5999000, "99:59"}};
  for (const Row& r : rows) {
    char buf[6];
    formatTime(r.ms, buf);
    CHECK_MESSAGE(std::string(buf) == r.text, r.ms << " ms");
  }
}

TEST_CASE("event names map both ways") {
  CHECK(eventFromName("START") == Event::Start);
  CHECK(eventFromName("PAUSE") == Event::Pause);
  CHECK(eventFromName("RESET") == Event::Reset);
  CHECK(eventFromName("SKIP") == Event::Skip);
  CHECK(eventFromName("nope") == Event::None);
}

#include "tap.h"

TEST_CASE("TapDetector fires once on release with the last coordinates") {
  TapDetector tap;
  int x = 0, y = 0;
  CHECK_FALSE(tap.update(true, 100, 200, 1000, x, y));  // press
  CHECK_FALSE(tap.update(true, 102, 201, 1020, x, y));  // still down
  CHECK_FALSE(tap.update(true, 101, 199, 1050, x, y));
  CHECK_FALSE(tap.update(false, 0, 0, 1060, x, y));     // brief release, debounced
  CHECK_FALSE(tap.update(false, 0, 0, 1080, x, y));
  CHECK(tap.update(false, 0, 0, 1100, x, y));           // 50 ms after the last press sample
  CHECK(x == 101);
  CHECK(y == 199);
  CHECK_FALSE(tap.update(false, 0, 0, 1200, x, y));     // no second event
}

TEST_CASE("TapDetector ignores a touch shorter than the minimum press") {
  TapDetector tap;
  int x = 0, y = 0;
  CHECK_FALSE(tap.update(true, 10, 10, 1000, x, y));
  CHECK_FALSE(tap.update(false, 0, 0, 1010, x, y));
  CHECK_FALSE(tap.update(false, 0, 0, 1100, x, y));
}

TEST_CASE("TapDetector bridges a flicker inside one press") {
  TapDetector tap;
  int x = 0, y = 0;
  CHECK_FALSE(tap.update(true, 50, 60, 1000, x, y));
  CHECK_FALSE(tap.update(true, 50, 60, 1040, x, y));
  CHECK_FALSE(tap.update(false, 0, 0, 1050, x, y));  // flicker
  CHECK_FALSE(tap.update(true, 52, 61, 1060, x, y));
  CHECK_FALSE(tap.update(false, 0, 0, 1090, x, y));
  CHECK(tap.update(false, 0, 0, 1110, x, y));
  CHECK(x == 52);
}

TEST_CASE("TapDetector works across the millis() wrap") {
  TapDetector tap;
  int x = 0, y = 0;
  const uint32_t t = 0xFFFFFFFFu - 20u;
  CHECK_FALSE(tap.update(true, 5, 6, t, x, y));
  CHECK_FALSE(tap.update(true, 5, 6, t + 40u, x, y));
  CHECK_FALSE(tap.update(false, 0, 0, t + 50u, x, y));
  CHECK(tap.update(false, 0, 0, t + 100u, x, y));
}

#include "app.h"

TEST_CASE("config changes are reported once, after BACK") {
  App app;
  CHECK_FALSE(app.takeConfigChanged());
  app.handle(UiAction::OpenSettings);
  app.handle(UiAction::FocusInc);
  CHECK_FALSE(app.takeConfigChanged());  // not saved until BACK
  app.handle(UiAction::Back);
  CHECK(app.takeConfigChanged());
  CHECK_FALSE(app.takeConfigChanged());  // reported once
  CHECK(app.config().focus == 30u * 60u);
}

TEST_CASE("BACK without a change reports nothing") {
  App app;
  app.handle(UiAction::OpenSettings);
  app.handle(UiAction::FocusInc);
  app.handle(UiAction::FocusDec);
  app.handle(UiAction::Back);
  CHECK_FALSE(app.takeConfigChanged());
}

TEST_CASE("adjusted() clamps at the limits") {
  Config c;
  for (int i = 0; i < 30; i++) c = adjusted(c, UiAction::FocusInc);
  CHECK(c.focus == 90u * 60u);
  for (int i = 0; i < 30; i++) c = adjusted(c, UiAction::FocusDec);
  CHECK(c.focus == 5u * 60u);
  for (int i = 0; i < 10; i++) c = adjusted(c, UiAction::RoundsInc);
  CHECK(c.rounds == 8);
  for (int i = 0; i < 10; i++) c = adjusted(c, UiAction::RoundsDec);
  CHECK(c.rounds == 1);
}

TEST_CASE("a saved config outside the limits is repaired") {
  Config bad;
  bad.focus = 0;
  bad.shortBreak = 99999;
  bad.longBreak = 7;
  bad.rounds = 0;
  const Config ok = sanitized(bad);
  CHECK(ok.focus == 5u * 60u);
  CHECK(ok.shortBreak == 30u * 60u);
  CHECK(ok.longBreak == 5u * 60u);
  CHECK(ok.rounds == 1);
  const Config fine = sanitized(Config{});
  CHECK(fine.focus == 1500u);
  CHECK(fine.rounds == 4);
}

#include "backlight.h"

namespace {
// Bright room reads 300, dark room reads 3000 (the mapping also works the other way round).
Backlight::Params params() {
  Backlight::Params p;
  p.ldrBright = 300;
  p.ldrDark = 3000;
  return p;
}
}  // namespace

TEST_CASE("Backlight is at full level in a bright room") {
  Backlight b(params());
  b.touch(0);
  b.sampleLdr(300);
  CHECK(b.level(1000, false) == params().maxLevel);
}

TEST_CASE("Backlight goes to the minimum level in a dark room") {
  Backlight b(params());
  b.touch(0);
  b.sampleLdr(3000);
  CHECK(b.level(1000, false) == params().minLevel);
}

TEST_CASE("Backlight follows the light linearly between the ends") {
  Backlight::Params p = params();
  p.minLevel = 40;
  p.maxLevel = 240;
  Backlight b(p);
  b.touch(0);
  b.sampleLdr(1650);  // halfway between 300 and 3000
  CHECK(b.level(0, false) == 140);
}

TEST_CASE("Backlight works when the sensor is wired the other way") {
  Backlight::Params p = params();
  p.ldrBright = 3000;
  p.ldrDark = 300;
  Backlight b(p);
  b.touch(0);
  b.sampleLdr(3000);
  CHECK(b.level(0, false) == p.maxLevel);
  Backlight d(p);
  d.touch(0);
  d.sampleLdr(300);
  CHECK(d.level(0, false) == p.minLevel);
}

TEST_CASE("Backlight clamps readings outside the calibrated range") {
  Backlight b(params());
  b.touch(0);
  b.sampleLdr(0);
  CHECK(b.level(0, false) == params().maxLevel);
  Backlight d(params());
  d.touch(0);
  d.sampleLdr(4095);
  CHECK(d.level(0, false) == params().minLevel);
}

TEST_CASE("Backlight smooths sudden light changes") {
  Backlight b(params());
  b.touch(0);
  b.sampleLdr(300);   // seeds at full level
  b.sampleLdr(3000);  // lamp off: one sample must not drop to the minimum
  CHECK(b.level(0, false) > params().minLevel);
  CHECK(b.level(0, false) < params().maxLevel);
  for (int i = 0; i < 100; i++) b.sampleLdr(3000);
  CHECK(b.level(0, false) == params().minLevel);
}

TEST_CASE("Backlight dims after a quiet time and a touch wakes it") {
  Backlight::Params p = params();
  Backlight b(p);
  b.touch(1000);
  b.sampleLdr(300);
  CHECK(b.level(1000 + p.dimAfterMs - 1, true) == p.maxLevel);
  CHECK(b.level(1000 + p.dimAfterMs, true) == p.dimLevel);
  b.touch(1000 + p.dimAfterMs + 5);
  CHECK(b.level(1000 + p.dimAfterMs + 6, true) == p.maxLevel);
}

TEST_CASE("Backlight never goes darker than the room allows when dimming") {
  Backlight::Params p = params();
  Backlight b(p);
  b.touch(0);
  b.sampleLdr(3000);  // dark room: ambient is already below the dim level
  p.dimLevel = 100;
  CHECK(b.level(p.dimAfterMs, true) <= p.minLevel);
}

TEST_CASE("Backlight turns off after a long quiet time, but not while the timer runs") {
  Backlight::Params p = params();
  Backlight b(p);
  b.touch(0);
  b.sampleLdr(300);
  CHECK(b.level(p.sleepAfterMs, false) == 0);
  CHECK(b.asleep(p.sleepAfterMs, false));
  CHECK(b.level(p.sleepAfterMs, true) == p.dimLevel);
  CHECK_FALSE(b.asleep(p.sleepAfterMs, true));
}

TEST_CASE("Backlight timing works across the millis() wrap") {
  Backlight::Params p = params();
  Backlight b(p);
  const uint32_t t = 0xFFFFFFFFu - 1000u;
  b.touch(t);
  b.sampleLdr(300);
  CHECK(b.level(t + p.dimAfterMs - 1, true) == p.maxLevel);
  CHECK(b.level(t + p.dimAfterMs, true) == p.dimLevel);
}
