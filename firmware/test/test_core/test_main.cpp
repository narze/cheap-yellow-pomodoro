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

#include "beeper.h"

TEST_CASE("Beeper is silent until played") {
  Beeper b;
  CHECK(b.frequency(0) == 0);
  CHECK(b.frequency(12345) == 0);
}

TEST_CASE("Beeper plays the tone for the given time, then stops") {
  Beeper b;
  b.play(2400, 30, 1000);
  CHECK(b.frequency(1000) == 2400);
  CHECK(b.frequency(1029) == 2400);
  CHECK(b.frequency(1030) == 0);
  CHECK(b.frequency(5000) == 0);
}

TEST_CASE("Beeper restarts when played again") {
  Beeper b;
  b.play(2400, 30, 1000);
  b.play(1800, 30, 1020);
  CHECK(b.frequency(1040) == 1800);
  CHECK(b.frequency(1050) == 0);
}

TEST_CASE("Beeper works across the millis() wrap") {
  Beeper b;
  const uint32_t t = 0xFFFFFFFFu - 10u;
  b.play(2400, 30, t);
  CHECK(b.frequency(t + 20u) == 2400);
  CHECK(b.frequency(t + 40u) == 0);
}

TEST_CASE("Only a tap on a button makes a click") {
  CHECK(wantsClick(Event::Start));
  CHECK(wantsClick(Event::Pause));
  CHECK(wantsClick(Event::Reset));
  CHECK(wantsClick(Event::Skip));
  CHECK_FALSE(wantsClick(Event::None));
  CHECK_FALSE(wantsClick(Event::Tick));
}
