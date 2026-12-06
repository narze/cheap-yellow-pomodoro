// App-level E2E: the shared scenarios driven by touch taps at pixel coordinates.
// This is the firmware twin of web/e2e/scenarios.spec.ts.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "../support/scenario.h"
#include "app.h"

using namespace pomodoro;

namespace {
struct Point { int x, y; };

Point center(const Rect& r) { return {r.x + r.w / 2, r.y + r.h / 2}; }

Point buttonCenter(Button b) {
  switch (b) {
    case Button::Reset: return center(kResetRect);
    case Button::Toggle: return center(kToggleRect);
    case Button::Skip: return center(kSkipRect);
    default: return {0, 0};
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
          CHECK(app.onTouch(p.x, p.y, at) == expected);
        }
        testsupport::checkExpect(app.view(at), step["expect"].as<JsonObjectConst>());
        index++;
      }
    }
  });
}

TEST_CASE("hit boxes match shared/layout.json") {
  JsonDocument layout = testsupport::readLayout();
  CHECK(kScreenW == layout["screen"]["w"].as<int>());
  CHECK(kScreenH == layout["screen"]["h"].as<int>());
  CHECK(kRing.cx == layout["ring"]["cx"].as<int>());
  CHECK(kRing.cy == layout["ring"]["cy"].as<int>());
  CHECK(kRing.r == layout["ring"]["r"].as<int>());
  CHECK(kRing.stroke == layout["ring"]["stroke"].as<int>());

  struct Named { const char* name; const Rect& rect; Button button; };
  const Named all[] = {{"reset", kResetRect, Button::Reset}, {"toggle", kToggleRect, Button::Toggle}, {"skip", kSkipRect, Button::Skip}};
  for (const Named& n : all) {
    INFO("button " << n.name);
    JsonObjectConst want = layout["buttons"][n.name].as<JsonObjectConst>();
    CHECK(n.rect.x == want["x"].as<int>());
    CHECK(n.rect.y == want["y"].as<int>());
    CHECK(n.rect.w == want["w"].as<int>());
    CHECK(n.rect.h == want["h"].as<int>());
    // Edges are inclusive at the start and exclusive at the end.
    CHECK(hitTest(n.rect.x, n.rect.y) == n.button);
    CHECK(hitTest(n.rect.x + n.rect.w - 1, n.rect.y + n.rect.h - 1) == n.button);
    CHECK(hitTest(n.rect.x - 1, n.rect.y) == Button::None);
    CHECK(hitTest(n.rect.x + n.rect.w, n.rect.y) == Button::None);
    CHECK(hitTest(n.rect.x, n.rect.y - 1) == Button::None);
    CHECK(hitTest(n.rect.x, n.rect.y + n.rect.h) == Button::None);
  }
}

TEST_CASE("a tap outside every button does nothing") {
  App app(Config{3, 1, 2, 2});
  CHECK(app.onTouch(160, 98, 0) == Event::None);   // ring center
  CHECK(app.onTouch(-5, 300, 0) == Event::None);   // off screen
  CHECK(app.view(0).phase == Phase::Idle);
}
