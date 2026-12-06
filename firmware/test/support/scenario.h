#pragma once
// Test helper: loads shared/scenarios/*.json and checks a View against `expect`.
#include <ArduinoJson.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "app.h"

namespace testsupport {

inline JsonDocument readJson(const std::filesystem::path& path) {
  std::ifstream in(path);
  REQUIRE_MESSAGE(in.good(), "cannot open " << path.string());
  std::stringstream buffer;
  buffer << in.rdbuf();
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, buffer.str());
  REQUIRE_MESSAGE(!err, path.string() << ": " << err.c_str());
  return doc;
}

inline JsonDocument readLayout() { return readJson(std::filesystem::path(SHARED_DIR) / "layout.json"); }

inline pomodoro::Config configFrom(JsonVariantConst json) {
  pomodoro::Config config;  // defaults apply when the scenario has no config
  if (json.isNull()) return config;
  config.focus = json["focus"].as<uint32_t>();
  config.shortBreak = json["short"].as<uint32_t>();
  config.longBreak = json["long"].as<uint32_t>();
  config.rounds = json["rounds"].as<uint8_t>();
  if (!json["autoBreak"].isNull()) config.autoBreak = json["autoBreak"].as<bool>();
  if (!json["autoFocus"].isNull()) config.autoFocus = json["autoFocus"].as<bool>();
  return config;
}

inline void forEachScenario(const std::function<void(const std::string& file, JsonDocument& doc)>& fn) {
  std::vector<std::filesystem::path> files;
  for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(SHARED_DIR) / "scenarios")) {
    if (entry.path().extension() == ".json") files.push_back(entry.path());
  }
  std::sort(files.begin(), files.end());
  REQUIRE_MESSAGE(!files.empty(), "no scenario files found");
  for (const auto& file : files) {
    JsonDocument doc = readJson(file);
    fn(file.filename().string(), doc);
  }
}

inline void checkExpect(const pomodoro::View& v, JsonObjectConst expect) {
  for (JsonPairConst kv : expect) {
    const std::string key = kv.key().c_str();
    INFO("expect key: " << key);
    if (key == "phase") CHECK(std::string(pomodoro::phaseName(v.phase)) == kv.value().as<std::string>());
    else if (key == "running") CHECK(v.running == kv.value().as<bool>());
    else if (key == "round") { INFO("actual round " << int(v.round) << ", phase " << pomodoro::phaseName(v.phase)); CHECK(v.round == kv.value().as<int>()); }
    else if (key == "completed") CHECK(v.completed == kv.value().as<int>());
    else if (key == "remainingMs") CHECK(v.remainingMs == kv.value().as<uint32_t>());
    else if (key == "totalMs") CHECK(v.totalMs == kv.value().as<uint32_t>());
    else if (key == "timeText") CHECK(std::string(v.timeText) == kv.value().as<std::string>());
    else if (key == "label") CHECK(std::string(v.label) == kv.value().as<std::string>());
    else if (key == "toggleLabel") CHECK(std::string(v.toggleLabel) == kv.value().as<std::string>());
    else if (key == "screen") CHECK(std::string(pomodoro::screenName(v.screen)) == kv.value().as<std::string>());
    else if (key == "focusMin") CHECK(v.focusMin == kv.value().as<int>());
    else if (key == "shortMin") CHECK(v.shortMin == kv.value().as<int>());
    else if (key == "longMin") CHECK(v.longMin == kv.value().as<int>());
    else if (key == "roundsTotal") CHECK(v.roundsTotal == kv.value().as<int>());
    else if (key == "pomodoros") CHECK(v.pomodoros == kv.value().as<uint32_t>());
    else if (key == "autoBreak") CHECK(v.autoBreak == kv.value().as<bool>());
    else if (key == "autoFocus") CHECK(v.autoFocus == kv.value().as<bool>());
    else if (key == "led") CHECK(std::string(pomodoro::ledName(v.led)) == kv.value().as<std::string>());
    else FAIL("unknown expect key: " << key);
  }
}

}  // namespace testsupport
