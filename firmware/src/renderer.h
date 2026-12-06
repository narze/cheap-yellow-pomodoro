#pragma once
#include "view.h"

// Draws a View on the CYD with TFT_eSPI. Redraws only the parts that changed.
class Renderer {
 public:
  void begin(const pomodoro::Config& config);
  void render(const pomodoro::View& view, const pomodoro::Config& config);

 private:
  void drawRing(const pomodoro::View& view, uint16_t accent);
  void drawTime(const pomodoro::View& view);
  void drawLabel(const pomodoro::View& view, uint16_t accent);
  void drawDots(const pomodoro::View& view, const pomodoro::Config& config, uint16_t accent);
  void drawButtons(const pomodoro::View& view, uint16_t accent);

  bool first_ = true;
  uint16_t accent_ = 0;
  int ringDegrees_ = -1;
  char timeText_[6] = "";
  const char* label_ = nullptr;
  const char* toggle_ = nullptr;
  uint8_t completed_ = 255;
};
