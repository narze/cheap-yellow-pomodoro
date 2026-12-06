#pragma once
#include "app.h"

// Draws a View on the CYD with TFT_eSPI. Redraws only the parts that changed.
class Renderer {
 public:
  void begin();
  void render(const pomodoro::View& view, const pomodoro::StatsView& stats);

 private:
  void renderTimer(const pomodoro::View& view);
  void renderSettings(const pomodoro::View& view);
  void renderStats(const pomodoro::StatsView& stats);
  void drawRing(const pomodoro::View& view, uint16_t accent);
  void drawTime(const pomodoro::View& view);
  void drawClock(const pomodoro::View& view);
  void drawLabel(const pomodoro::View& view, uint16_t accent);
  void drawDots(const pomodoro::View& view, uint16_t accent);
  void drawButtons(const pomodoro::View& view, uint16_t accent);
  void drawGear(bool show);
  void drawStatsButton(bool show);

  bool first_ = true;
  pomodoro::Screen screen_ = pomodoro::Screen::Timer;
  uint16_t accent_ = 0;
  int ringDegrees_ = -1;
  char timeText_[6] = "";
  char clockText_[6] = "";
  const char* label_ = nullptr;
  const char* toggle_ = nullptr;
  uint8_t completed_ = 255;
  uint8_t roundsTotal_ = 0;
  int gearShown_ = -1;
  uint32_t statsKey_ = 0;  // checksum of the stats on screen
  uint8_t shown_[4] = {255, 255, 255, 255};  // settings values on screen
  uint8_t autoShown_[2] = {255, 255};        // auto start switches on screen
};
