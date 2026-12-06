#include "renderer.h"

#include <TFT_eSPI.h>

#include "app.h"

using namespace pomodoro;

namespace {
TFT_eSPI tft;

constexpr uint16_t kBlack = TFT_BLACK;
constexpr uint16_t kTrack = 0x2124;   // dark grey
constexpr uint16_t kButtonFill = 0x10A2;
constexpr uint16_t kButtonEdge = 0x39E7;

uint16_t accentFor(Led led) {
  switch (led) {
    case Led::Red: return tft.color565(255, 90, 54);
    case Led::Green: return tft.color565(46, 204, 113);
    default: return tft.color565(91, 91, 102);
  }
}

void drawButton(const Rect& r, const char* text, uint16_t edge, uint16_t textColor) {
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 8, kButtonFill);
  tft.drawRoundRect(r.x, r.y, r.w, r.h, 8, edge);
  tft.drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 7, edge);
  tft.setTextColor(textColor, kButtonFill);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(0);
  tft.drawString(text, r.x + r.w / 2, r.y + r.h / 2, 2);
}
}  // namespace

void Renderer::begin(const Config&) {
  tft.init();
  tft.setRotation(1);  // landscape 320x240
  tft.fillScreen(kBlack);
  first_ = true;
}

void Renderer::render(const View& view, const Config& config) {
  const uint16_t accent = accentFor(view.led);
  const bool accentChanged = first_ || accent != accent_;

  const int degrees = view.totalMs ? static_cast<int>((static_cast<uint64_t>(view.remainingMs) * 360u) / view.totalMs) : 0;
  const bool ringChanged = accentChanged || degrees != ringDegrees_;
  if (ringChanged) {
    drawRing(view, accent);
    ringDegrees_ = degrees;
  }
  if (ringChanged || strcmp(timeText_, view.timeText) != 0) {
    drawTime(view);
    strcpy(timeText_, view.timeText);
  }
  if (accentChanged || label_ != view.label) {
    drawLabel(view, accent);
    label_ = view.label;
  }
  if (accentChanged || completed_ != view.completed) {
    drawDots(view, config, accent);
    completed_ = view.completed;
  }
  if (accentChanged || toggle_ != view.toggleLabel) {
    drawButtons(view, accent);
    toggle_ = view.toggleLabel;
  }
  accent_ = accent;
  first_ = false;
}

void Renderer::drawRing(const View& view, uint16_t accent) {
  const Ring& ring = kRing;
  const int inner = ring.r - ring.stroke;
  // Clear the whole disc, then draw the track and the remaining arc.
  tft.fillCircle(ring.cx, ring.cy, ring.r + 1, kBlack);
  tft.drawSmoothArc(ring.cx, ring.cy, ring.r, inner, 0, 360, kTrack, kBlack, false);
  const int degrees = view.totalMs ? static_cast<int>((static_cast<uint64_t>(view.remainingMs) * 360u) / view.totalMs) : 0;
  if (degrees <= 0) return;
  // TFT_eSPI arcs start at 6 o'clock; shift by 180 so the ring starts at 12 o'clock.
  const int start = 180;
  const int end = start + degrees;
  if (end <= 360) {
    tft.drawSmoothArc(ring.cx, ring.cy, ring.r, inner, start, end, accent, kTrack, true);
  } else {
    tft.drawSmoothArc(ring.cx, ring.cy, ring.r, inner, start, 360, accent, kTrack, true);
    tft.drawSmoothArc(ring.cx, ring.cy, ring.r, inner, 0, end - 360, accent, kTrack, true);
  }
}

void Renderer::drawTime(const View& view) {
  tft.setFreeFont(&FreeSansBold18pt7b);
  tft.setTextColor(TFT_WHITE, kBlack);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(tft.textWidth("00:00") + 4);
  tft.drawString(view.timeText, kRing.cx, kRing.cy);
  tft.setTextPadding(0);
}

void Renderer::drawLabel(const View& view, uint16_t accent) {
  tft.setTextColor(accent, kBlack);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(160);
  tft.drawString(view.label, kScreenW / 2, 16, 2);
  tft.setTextPadding(0);
}

void Renderer::drawDots(const View& view, const Config& config, uint16_t accent) {
  tft.fillRect(0, 166, kScreenW, 20, kBlack);
  for (int i = 0; i < config.rounds; i++) {
    const int x = kScreenW / 2 + static_cast<int>((i - (config.rounds - 1) / 2.0f) * 18);
    if (i < view.completed) tft.fillCircle(x, 176, 5, accent);
    else tft.drawCircle(x, 176, 5, accent);
  }
}

void Renderer::drawButtons(const View& view, uint16_t accent) {
  drawButton(kResetRect, "RESET", kButtonEdge, TFT_WHITE);
  drawButton(kToggleRect, view.toggleLabel, accent, accent);
  drawButton(kSkipRect, "SKIP", kButtonEdge, TFT_WHITE);
}
