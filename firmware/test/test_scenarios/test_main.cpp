// Runs every shared scenario against the core state machine and the view.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "../support/scenario.h"

using namespace pomodoro;

TEST_CASE("shared scenarios (core + view)") {
  testsupport::forEachScenario([](const std::string& file, JsonDocument& doc) {
    SUBCASE(file.c_str()) {
      const Config config = testsupport::configFrom(doc["config"]);
      State state = initialState();
      int index = 0;
      for (JsonObjectConst step : doc["steps"].as<JsonArrayConst>()) {
        const uint32_t at = step["at"].as<uint32_t>();
        INFO(file << " step " << index << " at=" << at);
        state = reduce(state, Event::Tick, at, config);
        if (!step["event"].isNull()) state = reduce(state, eventFromName(step["event"].as<const char*>()), at, config);
        testsupport::checkExpect(buildView(state, at, config), step["expect"].as<JsonObjectConst>());
        index++;
      }
    }
  });
}
