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
