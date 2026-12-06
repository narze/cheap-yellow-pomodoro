// Firmware-only checks that the shared scenarios cannot express.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <string.h>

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

#include "stats.h"

TEST_CASE("focusDone counts only focus phases that end by themselves") {
  State s = reduce(initialState(), Event::Start, 0, kCfg);
  s = reduce(s, Event::Tick, 3000, kCfg);
  CHECK(s.focusDone == 1u);
  CHECK(reduce(s, Event::Reset, 3100, kCfg).focusDone == 1u);  // RESET keeps the count
  s = reduce(s, Event::Tick, 9000, kCfg);                      // round 2 and the long break
  CHECK(s.phase == Phase::Idle);
  CHECK(s.focusDone == 2u);

  State skipped = reduce(initialState(), Event::Start, 0, kCfg);
  skipped = reduce(skipped, Event::Skip, 500, kCfg);
  CHECK(skipped.focusDone == 0u);
}

TEST_CASE("DailyStats counts per day") {
  DailyStats st;
  CHECK(st.today(100) == 0);
  st.record(100);
  st.record(100);
  st.record(101);
  CHECK(st.today(100) == 2);
  CHECK(st.today(101) == 1);
  CHECK(st.today(102) == 0);
}

TEST_CASE("DailyStats week() lines up the last 7 days, oldest first, gaps are zero") {
  DailyStats st;
  st.record(95);
  st.record(98, 3);
  st.record(100, 2);
  uint16_t w[DailyStats::kDays];
  st.week(100, w);
  // days 94, 95, 96, 97, 98, 99, 100
  const uint16_t want[DailyStats::kDays] = {0, 1, 0, 0, 3, 0, 2};
  for (int i = 0; i < DailyStats::kDays; i++) CHECK_MESSAGE(w[i] == want[i], "slot " << i);
}

TEST_CASE("DailyStats forgets days older than 7 distinct days") {
  DailyStats st;
  for (uint32_t d = 1; d <= 8; d++) st.record(d);
  CHECK(st.today(1) == 0);  // evicted
  CHECK(st.today(2) == 1);
  CHECK(st.today(8) == 1);
}

TEST_CASE("DailyStats ignores a clock that jumps back") {
  DailyStats st;
  st.record(200);
  st.record(150);  // the clock went back: count into the newest day
  CHECK(st.today(200) == 2);
  CHECK(st.today(150) == 0);
}

TEST_CASE("DailyStats saves to bytes and loads back") {
  DailyStats a;
  a.record(10, 4);
  a.record(11, 2);
  uint8_t blob[DailyStats::kBlobSize];
  a.toBytes(blob);
  DailyStats b;
  CHECK(b.fromBytes(blob, sizeof(blob)));
  CHECK(b.today(10) == 4);
  CHECK(b.today(11) == 2);
}

TEST_CASE("DailyStats rejects bad blobs and keeps its data") {
  DailyStats a;
  a.record(10, 4);
  uint8_t blob[DailyStats::kBlobSize];
  a.toBytes(blob);

  DailyStats b;
  b.record(7, 1);
  CHECK_FALSE(b.fromBytes(blob, sizeof(blob) - 1));  // wrong size
  uint8_t bad[DailyStats::kBlobSize];
  memcpy(bad, blob, sizeof(bad));
  bad[0] ^= 0xFF;  // wrong magic
  CHECK_FALSE(b.fromBytes(bad, sizeof(bad)));
  memcpy(bad, blob, sizeof(bad));
  bad[DailyStats::kBlobSize - 1] = 0xFF;  // absurd count
  bad[DailyStats::kBlobSize - 2] = 0xFF;
  CHECK_FALSE(b.fromBytes(bad, sizeof(bad)));
  CHECK(b.today(7) == 1);
  CHECK_FALSE(b.fromBytes(nullptr, 0));
}

TEST_CASE("dayFromEpoch uses the local time zone") {
  CHECK(dayFromEpoch(0, 0) == 0u);
  CHECK(dayFromEpoch(86399, 0) == 0u);
  CHECK(dayFromEpoch(86400, 0) == 1u);
  CHECK(dayFromEpoch(86400 - 1, 7 * 3600) == 1u);  // 06:59 UTC+7 ... next local day already
  CHECK(dayFromEpoch(1700000000, 7 * 3600) == 19676u);
  CHECK(dayFromEpoch(-5, 0) == 0u);  // before 1970: treated as unknown
}

TEST_CASE("weekdayFromDay: 0 is Monday") {
  CHECK(weekdayFromDay(0) == 3);      // 1970-01-01 was a Thursday
  CHECK(weekdayFromDay(19676) == 2);  // 2023-11-15 was a Wednesday
  CHECK(weekdayFromDay(4) == 0);      // Monday
}

TEST_CASE("App records pomodoros into today's stats") {
  App app(Config{3, 1, 2, 2});
  app.setDay(100);
  app.handle(Event::Start, 0);
  app.tick(3000);
  CHECK(app.stats().today(100) == 1);
  CHECK(app.takeStatsChanged());
  CHECK_FALSE(app.takeStatsChanged());

  app.setDay(101);  // midnight passes
  app.tick(4000);
  app.tick(7000);  // second focus ends
  CHECK(app.stats().today(101) == 1);
  CHECK(app.stats().today(100) == 1);
}

TEST_CASE("App does not count a skipped focus phase") {
  App app(Config{3, 1, 2, 2});
  app.setDay(5);
  app.handle(Event::Start, 0);
  app.handle(Event::Skip, 500);
  CHECK(app.stats().today(5) == 0);
  CHECK_FALSE(app.takeStatsChanged());
}

TEST_CASE("App stats screen opens in IDLE and BACK returns without saving settings") {
  App app;
  app.handle(UiAction::OpenStats);
  CHECK(app.screen() == Screen::Stats);
  app.handle(UiAction::Back);
  CHECK(app.screen() == Screen::Timer);
  CHECK_FALSE(app.takeConfigChanged());

  app.handle(Event::Start, 0);
  app.handle(UiAction::OpenStats);
  CHECK(app.screen() == Screen::Timer);  // not while the timer runs
}

TEST_CASE("App loads saved stats") {
  DailyStats saved;
  saved.record(42, 6);
  uint8_t blob[DailyStats::kBlobSize];
  saved.toBytes(blob);
  App app;
  CHECK(app.loadStats(blob, sizeof(blob)));
  app.setDay(42);
  CHECK(app.stats().today(42) == 6);
}

TEST_CASE("barHeight scales to the busiest day and keeps a visible stub") {
  CHECK(barHeight(0, 10, 50) == 0);
  CHECK(barHeight(10, 10, 50) == 50);
  CHECK(barHeight(5, 10, 50) == 25);
  CHECK(barHeight(1, 100, 50) == 2);   // tiny but visible
  CHECK(barHeight(3, 0, 50) == 0);     // nothing to scale against
}

TEST_CASE("App builds a stats view with the date flag, today and the week") {
  App app(Config{3, 1, 2, 2});
  app.handle(Event::Start, 0);
  app.tick(3000);  // day 0: the clock is unknown
  StatsView v = app.statsView();
  CHECK_FALSE(v.hasDate);
  CHECK(v.total == 1);

  App dated(Config{3, 1, 2, 2});
  dated.setDay(19676);  // a Wednesday
  dated.handle(Event::Start, 0);
  dated.tick(3000);
  v = dated.statsView();
  CHECK(v.hasDate);
  CHECK(v.today == 1);
  CHECK(v.week[6] == 1);
  CHECK(v.week[5] == 0);
  CHECK(v.lastWeekday == 2);
}

TEST_CASE("Stats columns run Sunday to Saturday, one column per weekday") {
  App app(Config{3, 1, 2, 2});
  app.setDay(19676);  // a Wednesday
  app.handle(Event::Start, 0);
  app.tick(3000);  // 1 pomodoro on Wednesday
  StatsView v = app.statsView();
  CHECK(v.todayColumn == 3);  // Sun Mon Tue Wed
  CHECK(v.byWeekday[3] == 1);
  CHECK(v.byWeekday[0] == 0);
  CHECK(v.byWeekday[6] == 0);

  // Next Sunday (4 days later): Wednesday is still in the 7-day window, and Sunday is column 0.
  app.setDay(19680);
  app.tick(7000);  // short break ends at 4000, the next focus at 7000 (auto-continue)
  v = app.statsView();
  CHECK(v.todayColumn == 0);
  CHECK(v.byWeekday[0] == 1);  // today (Sunday)
  CHECK(v.byWeekday[3] == 1);  // Wednesday, 4 days ago
}

#include "clocksync.h"

TEST_CASE("ClockSync begins at boot, finishes on success, and waits 12 hours") {
  ClockSync sync;
  CHECK(sync.poll(0, false) == SyncAction::Begin);
  CHECK(sync.poll(1000, false) == SyncAction::None);   // still connecting
  CHECK(sync.poll(5000, true) == SyncAction::Finish);  // time arrived
  CHECK(sync.poll(5001, true) == SyncAction::None);
  CHECK(sync.poll(5000 + 12u * 3600u * 1000u - 1, false) == SyncAction::None);
  CHECK(sync.poll(5000 + 12u * 3600u * 1000u, false) == SyncAction::Begin);
}

TEST_CASE("ClockSync gives up after 30 seconds and retries in 10 minutes") {
  ClockSync sync;
  CHECK(sync.poll(0, false) == SyncAction::Begin);
  CHECK(sync.poll(29999, false) == SyncAction::None);
  CHECK(sync.poll(30000, false) == SyncAction::Abort);
  CHECK(sync.poll(30000 + 10u * 60u * 1000u - 1, false) == SyncAction::None);
  CHECK(sync.poll(30000 + 10u * 60u * 1000u, false) == SyncAction::Begin);
}

TEST_CASE("ClockSync works across the millis() wrap") {
  ClockSync sync;
  const uint32_t t = 0xFFFFFFFFu - 100u;  // 100 ms before the wrap
  CHECK(sync.poll(t, false) == SyncAction::Begin);     // boot happened at t
  CHECK(sync.poll(t + 50u, true) == SyncAction::Finish);
  const uint32_t due = t + 50u + 12u * 3600u * 1000u;  // wraps past zero
  CHECK(sync.poll(due - 1u, false) == SyncAction::None);
  CHECK(sync.poll(due, false) == SyncAction::Begin);
}

#include "clocktext.h"

TEST_CASE("formatClock prints local HH:MM and rejects an unset clock") {
  char out[6];
  // 2026-12-06 12:00:00 UTC = 1796558400. In UTC+7 it is 19:00.
  CHECK(formatClock(1796558400, 7 * 3600, out));
  CHECK(strcmp(out, "19:00") == 0);
  CHECK(formatClock(1796558400 + 5 * 3600 + 7 * 60 + 59, 7 * 3600, out));  // 00:07:59 next day
  CHECK(strcmp(out, "00:07") == 0);
  CHECK(formatClock(1796558400 - 12 * 3600, 0, out));  // midnight UTC
  CHECK(strcmp(out, "00:00") == 0);
  CHECK(formatClock(1796558400 - 12 * 3600 - 1, 0, out));
  CHECK(strcmp(out, "23:59") == 0);
  CHECK_FALSE(formatClock(0, 7 * 3600, out));  // clock never set
  CHECK(out[0] == '\0');
  CHECK_FALSE(formatClock(1600000000, 0, out));  // before the minimum valid date
}

TEST_CASE("App shows the clock text only in IDLE on the timer screen") {
  App app(Config{3, 1, 2, 2});
  CHECK(strcmp(app.view(0).clockText, "") == 0);  // no clock yet
  app.setClockText("19:05");
  CHECK(strcmp(app.view(0).clockText, "19:05") == 0);
  app.handle(Event::Start, 0);
  CHECK(strcmp(app.view(0).clockText, "") == 0);  // running: hidden
  app.handle(Event::Reset, 100);
  CHECK(strcmp(app.view(100).clockText, "19:05") == 0);
  app.setClockText("");
  CHECK(strcmp(app.view(100).clockText, "") == 0);
}

#include <ArduinoJson.h>

#include "remote.h"

TEST_CASE("parseRemoteCommand maps the four timer commands and rejects the rest") {
  Event e = Event::None;
  CHECK(parseRemoteCommand("start", e));
  CHECK(e == Event::Start);
  CHECK(parseRemoteCommand("pause", e));
  CHECK(e == Event::Pause);
  CHECK(parseRemoteCommand("reset", e));
  CHECK(e == Event::Reset);
  CHECK(parseRemoteCommand("skip", e));
  CHECK(e == Event::Skip);
  e = Event::None;
  CHECK_FALSE(parseRemoteCommand("tick", e));   // internal event, not a command
  CHECK_FALSE(parseRemoteCommand("START", e));  // exact lower case only
  CHECK_FALSE(parseRemoteCommand("", e));
  CHECK_FALSE(parseRemoteCommand(nullptr, e));
  CHECK(e == Event::None);
}

TEST_CASE("tokenMatches needs a non-empty equal token") {
  CHECK(tokenMatches("s3cret", "s3cret"));
  CHECK_FALSE(tokenMatches("s3cret", "s3cres"));
  CHECK_FALSE(tokenMatches("s3cret", "s3cret2"));
  CHECK_FALSE(tokenMatches("s3cret", "s3cre"));
  CHECK_FALSE(tokenMatches("s3cret", ""));
  CHECK_FALSE(tokenMatches("s3cret", nullptr));
  CHECK_FALSE(tokenMatches("", ""));  // a missing token never opens the door
  CHECK_FALSE(tokenMatches(nullptr, "x"));
}

TEST_CASE("status JSON describes the timer and the pomodoro count") {
  App app(Config{3, 1, 2, 2});
  app.setDay(19676);
  char buf[512];

  size_t n = buildStatusJson(app, 0, buf, sizeof(buf));
  REQUIRE(n > 0);
  JsonDocument doc;
  REQUIRE(deserializeJson(doc, buf) == DeserializationError::Ok);
  CHECK(strcmp(doc["phase"], "IDLE") == 0);
  CHECK(doc["running"] == false);
  CHECK(strcmp(doc["timeText"], "00:03") == 0);
  CHECK(strcmp(doc["label"], "READY") == 0);
  CHECK(strcmp(doc["toggleLabel"], "START") == 0);
  CHECK(doc["round"] == 1);
  CHECK(doc["roundsTotal"] == 2);
  CHECK(doc["pomodoros"] == 0);
  CHECK(strcmp(doc["screen"], "timer") == 0);

  app.handle(Event::Start, 0);
  n = buildStatusJson(app, 1000, buf, sizeof(buf));
  REQUIRE(n > 0);
  doc.clear();
  REQUIRE(deserializeJson(doc, buf) == DeserializationError::Ok);
  CHECK(strcmp(doc["phase"], "FOCUS") == 0);
  CHECK(doc["running"] == true);
  CHECK(strcmp(doc["timeText"], "00:02") == 0);
  CHECK(doc["remainingMs"] == 2000);
  CHECK(doc["totalMs"] == 3000);
  CHECK(strcmp(doc["toggleLabel"], "PAUSE") == 0);

  app.tick(3000);  // focus ends by itself: one pomodoro
  buildStatusJson(app, 3000, buf, sizeof(buf));
  doc.clear();
  REQUIRE(deserializeJson(doc, buf) == DeserializationError::Ok);
  CHECK(doc["pomodoros"] == 1);
  CHECK(strcmp(doc["label"], "SHORT BREAK") == 0);
}

TEST_CASE("status JSON carries the idle clock and the stats for the phone") {
  App app(Config{3, 1, 2, 2});
  app.setDay(19676);  // a Wednesday
  char buf[512];
  JsonDocument doc;

  // No clock yet: empty text. No pomodoro yet: all zeros.
  REQUIRE(buildStatusJson(app, 0, buf, sizeof(buf)) > 0);
  REQUIRE(deserializeJson(doc, buf) == DeserializationError::Ok);
  CHECK(strcmp(doc["clock"], "") == 0);
  CHECK(doc["hasDate"] == true);
  CHECK(doc["today"] == 0);
  CHECK(doc["week"].size() == 7);
  CHECK(doc["todayColumn"] == 3);  // Wednesday, Sunday is column 0

  app.setClockText("19:05");
  app.handle(Event::Start, 0);
  app.tick(3000);  // one pomodoro today
  REQUIRE(buildStatusJson(app, 3000, buf, sizeof(buf)) > 0);
  doc.clear();
  REQUIRE(deserializeJson(doc, buf) == DeserializationError::Ok);
  CHECK(strcmp(doc["clock"], "") == 0);  // a break is running: the clock is hidden, like on the board
  CHECK(doc["today"] == 1);
  CHECK(doc["total"] == 1);
  CHECK(doc["week"][3] == 1);
  CHECK(doc["week"][0] == 0);

  app.handle(Event::Reset, 3100);
  REQUIRE(buildStatusJson(app, 3100, buf, sizeof(buf)) > 0);
  doc.clear();
  REQUIRE(deserializeJson(doc, buf) == DeserializationError::Ok);
  CHECK(strcmp(doc["clock"], "19:05") == 0);

  // Without a date only the total means something.
  App nodate(Config{3, 1, 2, 2});
  nodate.handle(Event::Start, 0);
  nodate.tick(3000);
  REQUIRE(buildStatusJson(nodate, 3000, buf, sizeof(buf)) > 0);
  doc.clear();
  REQUIRE(deserializeJson(doc, buf) == DeserializationError::Ok);
  CHECK(doc["hasDate"] == false);
  CHECK(doc["total"] == 1);
  CHECK(doc["pomodoros"] == 1);
}

TEST_CASE("status JSON reports false when the buffer is too small") {
  App app;
  char tiny[16];
  CHECK(buildStatusJson(app, 0, tiny, sizeof(tiny)) == 0);
}

#include "timersave.h"

namespace {
const int64_t kEpoch = 1796558400;  // a valid clock, 2026-12-06 12:00:00 UTC
const Config kSaveCfg{3, 1, 2, 2};  // focus 3 s, short 1 s, long 2 s, 2 rounds
}  // namespace

TEST_CASE("SavedTimer bytes round-trip and reject bad data") {
  SavedTimer in;
  in.phase = Phase::ShortBreak;
  in.running = true;
  in.round = 2;
  in.remainingMs = 123456;
  in.endsAtEpoch = kEpoch + 77;
  uint8_t blob[kTimerBlobSize];
  toBytes(in, blob);

  SavedTimer out;
  REQUIRE(fromBytes(blob, sizeof(blob), out));
  CHECK(out.phase == Phase::ShortBreak);
  CHECK(out.running);
  CHECK(out.round == 2);
  CHECK(out.remainingMs == 123456u);
  CHECK(out.endsAtEpoch == kEpoch + 77);

  SavedTimer keep;
  keep.round = 5;
  CHECK_FALSE(fromBytes(blob, sizeof(blob) - 1, keep));  // wrong size
  CHECK(keep.round == 5);                                // untouched on failure
  uint8_t bad[kTimerBlobSize];
  memcpy(bad, blob, sizeof(bad));
  bad[0] ^= 0xFF;
  CHECK_FALSE(fromBytes(bad, sizeof(bad), keep));  // magic
  memcpy(bad, blob, sizeof(bad));
  bad[1] = 9;
  CHECK_FALSE(fromBytes(bad, sizeof(bad), keep));  // version
  memcpy(bad, blob, sizeof(bad));
  bad[2] = 7;
  CHECK_FALSE(fromBytes(bad, sizeof(bad), keep));  // phase out of range
  memcpy(bad, blob, sizeof(bad));
  bad[4] = 0;
  CHECK_FALSE(fromBytes(bad, sizeof(bad), keep));  // round 0
  memcpy(bad, blob, sizeof(bad));
  bad[8] = 0x7F;  // remainingMs far above 6 hours
  CHECK_FALSE(fromBytes(bad, sizeof(bad), keep));
}

TEST_CASE("snapshot stores the end of a running phase as a real date and time") {
  App app(kSaveCfg);
  app.handle(Event::Start, 10000);                   // focus ends at 13000
  const SavedTimer s = app.snapshot(kEpoch, 11000);  // 2 s left
  CHECK(s.phase == Phase::Focus);
  CHECK(s.running);
  CHECK(s.round == 1);
  CHECK(s.endsAtEpoch == kEpoch + 2);
}

TEST_CASE("snapshot of a paused or idle timer keeps what is left, no clock needed") {
  App app(kSaveCfg);
  SavedTimer s = app.snapshot(0, 0);
  CHECK(s.phase == Phase::Idle);
  CHECK_FALSE(s.running);

  app.handle(Event::Start, 0);
  app.handle(Event::Pause, 1000);  // 2 s left
  s = app.snapshot(0, 5000);       // clock unknown
  CHECK(s.phase == Phase::Focus);
  CHECK_FALSE(s.running);
  CHECK(s.remainingMs == 2000u);
}

TEST_CASE("snapshot of a running timer without a clock falls back to paused") {
  App app(kSaveCfg);
  app.handle(Event::Start, 0);
  const SavedTimer s = app.snapshot(0, 1000);  // epoch 0: clock never set
  CHECK_FALSE(s.running);
  CHECK(s.remainingMs == 2000u);
}

TEST_CASE("restore continues a running phase after a power cut") {
  SavedTimer s;
  s.phase = Phase::Focus;
  s.running = true;
  s.round = 1;
  s.endsAtEpoch = kEpoch + 100;

  const Config cfg{600, 60, 120, 2};
  App app(cfg);
  // The board was off for a while. It boots (millis near 3000) and gets the clock: 60 s left.
  REQUIRE(app.restore(s, kEpoch + 40, 3000));
  View v = app.view(3000);
  CHECK(v.phase == Phase::Focus);
  CHECK(v.running);
  CHECK(v.remainingMs == 60000u);
  CHECK(v.round == 1);
  v = app.view(3000 + 10000);
  CHECK(v.remainingMs == 50000u);
}

TEST_CASE("restore moves on through phases that ended while the power was off") {
  SavedTimer s;
  s.phase = Phase::Focus;
  s.running = true;
  s.round = 1;
  s.endsAtEpoch = kEpoch;  // the focus ended exactly at the reference time

  App app(kSaveCfg);  // focus 3, short 1, long 2, 2 rounds
  app.setDay(19676);
  // 2 s later: the short break (1 s) is over, the second focus (3 s) has 2 s left.
  REQUIRE(app.restore(s, kEpoch + 2, 5000));
  View v = app.view(5000);
  CHECK(v.phase == Phase::Focus);
  CHECK(v.round == 2);
  CHECK(v.running);
  CHECK(v.remainingMs == 2000u);
  // The first focus ended by itself: one pomodoro for today.
  CHECK(app.statsView().today == 1);
  CHECK(app.takeStatsChanged());
}

TEST_CASE("restore respects the auto start settings") {
  SavedTimer s;
  s.phase = Phase::Focus;
  s.running = true;
  s.round = 1;
  s.endsAtEpoch = kEpoch;
  Config cfg = kSaveCfg;
  cfg.autoBreak = false;
  App app(cfg);
  REQUIRE(app.restore(s, kEpoch + 5, 5000));
  const View v = app.view(5000);
  CHECK(v.phase == Phase::ShortBreak);
  CHECK_FALSE(v.running);  // the break waits for START
  CHECK(v.remainingMs == 1000u);
}

TEST_CASE("restore after the whole cycle ended gives READY") {
  SavedTimer s;
  s.phase = Phase::LongBreak;
  s.running = true;
  s.round = 2;
  s.endsAtEpoch = kEpoch;
  App app(kSaveCfg);
  REQUIRE(app.restore(s, kEpoch + 60, 5000));
  const View v = app.view(5000);
  CHECK(v.phase == Phase::Idle);
  CHECK(v.round == 1);
}

TEST_CASE("restore of a paused phase needs no clock and keeps the time left") {
  SavedTimer s;
  s.phase = Phase::ShortBreak;
  s.running = false;
  s.round = 2;
  s.remainingMs = 700;
  App app(kSaveCfg);
  REQUIRE(app.restore(s, 0, 100));  // epoch 0: clock unknown
  const View v = app.view(100);
  CHECK(v.phase == Phase::ShortBreak);
  CHECK_FALSE(v.running);
  CHECK(v.remainingMs == 700u);
  CHECK(v.round == 2);
  CHECK(strcmp(v.toggleLabel, "RESUME") == 0);
}

TEST_CASE("restore keeps the finished rounds of an idle timer") {
  SavedTimer s;
  s.phase = Phase::Idle;
  s.round = 2;
  App app(kSaveCfg);
  REQUIRE(app.restore(s, 0, 0));
  const View v = app.view(0);
  CHECK(v.phase == Phase::Idle);
  CHECK(v.round == 2);
  CHECK(v.completed == 1);
}

TEST_CASE("restore of a running phase needs the clock") {
  SavedTimer s;
  s.phase = Phase::Focus;
  s.running = true;
  s.round = 1;
  s.endsAtEpoch = kEpoch + 2;
  App app(kSaveCfg);
  CHECK_FALSE(app.restore(s, 0, 100));  // clock still unknown: try again later
  CHECK(app.view(100).phase == Phase::Idle);
  CHECK(app.restore(s, kEpoch, 200));  // clock arrived
  CHECK(app.view(200).phase == Phase::Focus);
}

TEST_CASE("restore gives up on a timer that was off for more than a day") {
  SavedTimer s;
  s.phase = Phase::Focus;
  s.running = true;
  s.round = 1;
  s.endsAtEpoch = kEpoch;
  App app(kSaveCfg);
  CHECK_FALSE(app.restore(s, kEpoch + 25 * 3600, 100));
  CHECK(app.view(100).phase == Phase::Idle);
  CHECK(app.takeTimerChanged());  // the stale save is overwritten with READY
}

TEST_CASE("restore never gives more time than the phase has") {
  SavedTimer s;
  s.phase = Phase::Focus;
  s.running = true;
  s.round = 1;
  s.endsAtEpoch = kEpoch + 10000;  // far more than the 3 s focus (config changed, or bad flash)
  App app(kSaveCfg);
  REQUIRE(app.restore(s, kEpoch, 0));
  CHECK(app.view(0).remainingMs == 3000u);

  SavedTimer p;
  p.phase = Phase::Focus;
  p.remainingMs = 99999;
  App paused(kSaveCfg);
  REQUIRE(paused.restore(p, 0, 0));
  CHECK(paused.view(0).remainingMs == 3000u);
}

TEST_CASE("restore only works on a fresh app") {
  SavedTimer s;
  s.phase = Phase::Focus;
  s.running = true;
  s.round = 1;
  s.endsAtEpoch = kEpoch + 2;
  App app(kSaveCfg);
  app.handle(Event::Start, 0);  // the user already started something
  CHECK_FALSE(app.restore(s, kEpoch, 100));
  CHECK(app.view(100).remainingMs == 2900u);
}

TEST_CASE("the app reports when the timer needs saving") {
  App app(kSaveCfg);
  CHECK_FALSE(app.takeTimerChanged());
  app.tick(500);
  CHECK_FALSE(app.takeTimerChanged());
  app.handle(Event::Start, 1000);
  CHECK(app.takeTimerChanged());
  CHECK_FALSE(app.takeTimerChanged());  // once per change
  app.tick(2000);
  CHECK_FALSE(app.takeTimerChanged());  // a plain tick inside a phase
  app.tick(4000);                       // the focus ended: break started
  CHECK(app.takeTimerChanged());
  app.handle(Event::Pause, 4200);
  CHECK(app.takeTimerChanged());
  app.handle(Event::Pause, 4300);  // already paused: nothing changes
  CHECK_FALSE(app.takeTimerChanged());
}
