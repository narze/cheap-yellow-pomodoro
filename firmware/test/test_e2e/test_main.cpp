// App-level E2E: the shared scenarios driven by touch taps at pixel coordinates.
// This is the firmware twin of web/e2e/scenarios.spec.ts.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "../support/scenario.h"
#include "app.h"

using namespace pomodoro;

namespace {
struct Point { int x, y; };

Point center(const Rect& r) { return {r.x + r.w / 2, r.y + r.h / 2}; }

Point buttonCenter(Button b) { return center(buttonRect(b)); }

Button buttonForAction(UiAction a) {
  switch (a) {
    case UiAction::OpenSettings: return Button::Gear;
    case UiAction::Back: return Button::Back;
    case UiAction::FocusDec: return Button::FocusDec;
    case UiAction::FocusInc: return Button::FocusInc;
    case UiAction::ShortDec: return Button::ShortDec;
    case UiAction::ShortInc: return Button::ShortInc;
    case UiAction::LongDec: return Button::LongDec;
    case UiAction::LongInc: return Button::LongInc;
    case UiAction::RoundsDec: return Button::RoundsDec;
    case UiAction::RoundsInc: return Button::RoundsInc;
    case UiAction::AutoBreakToggle: return Button::AutoBreak;
    case UiAction::AutoFocusToggle: return Button::AutoFocus;
    default: return Button::None;
  }
}
}  // namespace

TEST_CASE("shared scenarios through touch taps") {
  testsupport::forEachScenario([](const std::string& file, JsonDocument& doc) {
    SUBCASE(file.c_str()) {
      App app(testsupport::configFrom(doc["config"]));
      int index = 0;
      for (JsonObjectConst step : doc["steps"].as<JsonArrayConst>()) {
        const uint32_t at = step["at"].as<uint32_t>();
        INFO(file << " step " << index << " at=" << at);
        app.tick(at);
        if (!step["event"].isNull()) {
          const std::string name = step["event"].as<std::string>();
          const std::string toggle = app.view(at).toggleLabel;
          Button button = Button::Toggle;
          Event expected = eventFromName(name.c_str());
          if (name == "START") CHECK_MESSAGE((toggle == "START" || toggle == "RESUME"), "toggle label was " << toggle);
          else if (name == "PAUSE") CHECK_MESSAGE(toggle == "PAUSE", "toggle label was " << toggle);
          else if (name == "RESET") button = Button::Reset;
          else if (name == "SKIP") button = Button::Skip;
          const Point p = buttonCenter(button);
          CHECK(app.onTouch(p.x, p.y, at).event == expected);
        }
        if (!step["action"].isNull()) {
                    // Only tap a button that is on screen now. (BACK sits where the timer toggle is.)
          const UiAction action = uiActionFromName(step["action"].as<const char*>());
          const Button button = buttonForAction(action);
          const Point p = buttonCenter(button);
          if (hitTest(p.x, p.y, app.screen(), app.state().phase == Phase::Idle) == button) app.onTouch(p.x, p.y, at);
        }
        testsupport::checkExpect(app.view(at), step["expect"].as<JsonObjectConst>());
        index++;
      }
    }
  });
}

namespace {
void checkRect(const Rect& got, JsonObjectConst want) {
  CHECK(got.x == want["x"].as<int>());
  CHECK(got.y == want["y"].as<int>());
  CHECK(got.w == want["w"].as<int>());
  CHECK(got.h == want["h"].as<int>());
}

// Edges are inclusive at the start and exclusive at the end.
void checkEdges(const Rect& r, Button button, Screen screen, bool idle) {
  CHECK(hitTest(r.x, r.y, screen, idle) == button);
  CHECK(hitTest(r.x + r.w - 1, r.y + r.h - 1, screen, idle) == button);
  CHECK(hitTest(r.x - 1, r.y, screen, idle) != button);
  CHECK(hitTest(r.x + r.w, r.y, screen, idle) != button);
  CHECK(hitTest(r.x, r.y - 1, screen, idle) != button);
  CHECK(hitTest(r.x, r.y + r.h, screen, idle) != button);
}
}  // namespace

TEST_CASE("hit boxes match shared/layout.json") {
  JsonDocument layout = testsupport::readLayout();
  CHECK(kScreenW == layout["screen"]["w"].as<int>());
  CHECK(kScreenH == layout["screen"]["h"].as<int>());
  CHECK(kRing.cx == layout["ring"]["cx"].as<int>());
  CHECK(kRing.cy == layout["ring"]["cy"].as<int>());
  CHECK(kRing.r == layout["ring"]["r"].as<int>());
  CHECK(kRing.stroke == layout["ring"]["stroke"].as<int>());

  struct Named { const char* name; Button button; };
  for (const Named& n : {Named{"reset", Button::Reset}, Named{"toggle", Button::Toggle}, Named{"skip", Button::Skip}}) {
    INFO("button " << n.name);
    checkRect(buttonRect(n.button), layout["buttons"][n.name].as<JsonObjectConst>());
    checkEdges(buttonRect(n.button), n.button, Screen::Timer, true);
  }

  INFO("gear");
  checkRect(buttonRect(Button::Gear), layout["gear"].as<JsonObjectConst>());
  checkEdges(buttonRect(Button::Gear), Button::Gear, Screen::Timer, true);

  INFO("stats");
  checkRect(buttonRect(Button::Stats), layout["stats"].as<JsonObjectConst>());
  checkEdges(buttonRect(Button::Stats), Button::Stats, Screen::Timer, true);
  CHECK(hitTest(kStatsRect.x + 1, kStatsRect.y + 1, Screen::Timer, false) == Button::None);  // hidden while not IDLE

  INFO("back");
  checkRect(buttonRect(Button::Back), layout["back"].as<JsonObjectConst>());
  checkEdges(buttonRect(Button::Back), Button::Back, Screen::Settings, true);
  checkEdges(buttonRect(Button::Back), Button::Back, Screen::Stats, true);

  INFO("auto start toggles");
  checkRect(buttonRect(Button::AutoBreak), layout["auto"]["break"].as<JsonObjectConst>());
  checkRect(buttonRect(Button::AutoFocus), layout["auto"]["focus"].as<JsonObjectConst>());
  checkEdges(buttonRect(Button::AutoBreak), Button::AutoBreak, Screen::Settings, true);
  checkEdges(buttonRect(Button::AutoFocus), Button::AutoFocus, Screen::Settings, true);

  struct Row { const char* key; Button minus; Button plus; };
  for (const Row& r : {Row{"focus", Button::FocusDec, Button::FocusInc}, Row{"short", Button::ShortDec, Button::ShortInc},
                       Row{"long", Button::LongDec, Button::LongInc}, Row{"rounds", Button::RoundsDec, Button::RoundsInc}}) {
    INFO("row " << r.key);
    checkRect(buttonRect(r.minus), layout["adjust"][r.key]["minus"].as<JsonObjectConst>());
    checkRect(buttonRect(r.plus), layout["adjust"][r.key]["plus"].as<JsonObjectConst>());
    checkEdges(buttonRect(r.minus), r.minus, Screen::Settings, true);
    checkEdges(buttonRect(r.plus), r.plus, Screen::Settings, true);
  }
}

TEST_CASE("buttons only hit on their own screen") {
  CHECK(hitTest(kToggleRect.x + 1, kToggleRect.y + 1, Screen::Timer, true) == Button::Toggle);
  CHECK(hitTest(kToggleRect.x + 1, kToggleRect.y + 1, Screen::Settings, true) == Button::Back);
  CHECK(hitTest(kGearRect.x + 1, kGearRect.y + 1, Screen::Timer, false) == Button::None);  // hidden while not IDLE
  CHECK(hitTest(kGearRect.x + 1, kGearRect.y + 1, Screen::Settings, true) == Button::None);
}

TEST_CASE("a tap outside every button does nothing") {
  App app(Config{3, 1, 2, 2});
  const Tap miss = app.onTouch(160, 98, 0);  // ring center
  CHECK(miss.event == Event::None);
  CHECK(miss.action == UiAction::None);
  CHECK(app.onTouch(-5, 300, 0).event == Event::None);  // off screen
  CHECK(app.view(0).phase == Phase::Idle);
}

TEST_CASE("stats screen through taps") {
  App app(Config{3, 1, 2, 2});
  app.setDay(100);
  app.tick(0);
  Point p = buttonCenter(Button::Stats);
  CHECK(app.onTouch(p.x, p.y, 0).action == UiAction::OpenStats);
  CHECK(app.view(0).screen == Screen::Stats);
  p = buttonCenter(Button::Back);
  CHECK(app.onTouch(p.x, p.y, 0).action == UiAction::Back);
  CHECK(app.view(0).screen == Screen::Timer);

  // Run one full focus phase by taps and the clock, then see it in the stats.
  p = buttonCenter(Button::Toggle);
  CHECK(app.onTouch(p.x, p.y, 0).event == Event::Start);
  app.tick(3000);
  CHECK(app.stats().today(100) == 1);
}
