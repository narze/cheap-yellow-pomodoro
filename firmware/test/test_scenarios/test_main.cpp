// Runs every shared scenario against the app model (state machine, settings, view).
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "../support/scenario.h"

using namespace pomodoro;

TEST_CASE("shared scenarios (app model + view)") {
  testsupport::forEachScenario([](const std::string& file, JsonDocument& doc) {
    SUBCASE(file.c_str()) {
      App app(testsupport::configFrom(doc["config"]));
      int index = 0;
      for (JsonObjectConst step : doc["steps"].as<JsonArrayConst>()) {
        const uint32_t at = step["at"].as<uint32_t>();
        INFO(file << " step " << index << " at=" << at);
        app.tick(at);
        if (!step["event"].isNull()) app.handle(eventFromName(step["event"].as<const char*>()), at);
        if (!step["action"].isNull()) {
          const UiAction action = uiActionFromName(step["action"].as<const char*>());
          REQUIRE_MESSAGE(action != UiAction::None, "unknown action " << step["action"].as<const char*>());
          app.handle(action);
        }
        testsupport::checkExpect(app.view(at), step["expect"].as<JsonObjectConst>());
        index++;
      }
    }
  });
}
