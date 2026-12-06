#include "renderer.h"

#include <TFT_eSPI.h>

#include <stdio.h>
#include <string.h>

#include "app.h"

using namespace pomodoro;

namespace {
TFT_eSPI tft;

constexpr uint16_t kBlack = TFT_BLACK;
constexpr uint16_t kTrack = 0x2124;   // dark grey
constexpr uint16_t kButtonFill = 0x10A2;
constexpr uint16_t kButtonEdge = 0x39E7;
constexpr uint16_t kHint = 0x9CF3;  // light grey

uint16_t accentFor(Led led) {
  switch (led) {
    case Led::Red: return tft.color565(255, 90, 54);
    case Led::Green: return tft.color565(46, 204, 113);
    default: return tft.color565(91, 91, 102);
  }
}

void drawButton(const Rect& r, const char* text, uint16_t edge, uint16_t textColor, int font) {
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 8, kButtonFill);
  tft.drawRoundRect(r.x, r.y, r.w, r.h, 8, edge);
  tft.drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 7, edge);
  tft.setTextColor(textColor, kButtonFill);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(0);
  tft.setTextFont(font);  // clears a free font: TFT_eSPI draws font 1 in the last free font otherwise
  tft.drawString(text, r.x + r.w / 2, r.y + r.h / 2, font);
}
}  // namespace

void Renderer::begin() {
  tft.init();
  tft.setRotation(1);  // landscape 320x240
  tft.fillScreen(kBlack);
  first_ = true;
}

void Renderer::render(const View& view, const StatsView& stats) {
  if (view.screen != screen_) {
    screen_ = view.screen;
    tft.fillScreen(kBlack);
    first_ = true;  // every part of the new screen must be drawn
  }
  if (view.screen == Screen::Settings) renderSettings(view);
  else if (view.screen == Screen::Stats) renderStats(stats);
  else renderTimer(view);
  first_ = false;
}

void Renderer::renderTimer(const View& view) {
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
  if (ringChanged || strcmp(clockText_, view.clockText) != 0) {
    drawClock(view);
    strcpy(clockText_, view.clockText);
  }
  if (accentChanged || label_ != view.label) {
    drawLabel(view, accent);
    label_ = view.label;
  }
  if (accentChanged || completed_ != view.completed || roundsTotal_ != view.roundsTotal) {
    drawDots(view, accent);
    completed_ = view.completed;
    roundsTotal_ = view.roundsTotal;
  }
  if (accentChanged || toggle_ != view.toggleLabel) {
    drawButtons(view, accent);
    toggle_ = view.toggleLabel;
  }
  const int gear = view.phase == Phase::Idle ? 1 : 0;
  if (first_ || gear != gearShown_) {
    drawGear(gear == 1);
    drawStatsButton(gear == 1);
    gearShown_ = gear;
  }
  accent_ = accent;
}

void Renderer::renderSettings(const View& view) {
  const uint8_t values[4] = {view.focusMin, view.shortMin, view.longMin, view.roundsTotal};
  if (first_) {
    tft.setTextColor(kHint, kBlack);
    tft.setTextDatum(MC_DATUM);
    tft.setTextPadding(0);
    tft.drawString("SETTINGS", kScreenW / 2, 16, 2);

    static const char* const kTitles[4] = {"Focus", "Short break", "Long break", "Rounds"};
    static const Button kMinus[4] = {Button::FocusDec, Button::ShortDec, Button::LongDec, Button::RoundsDec};
    static const Button kPlus[4] = {Button::FocusInc, Button::ShortInc, Button::LongInc, Button::RoundsInc};
    for (int i = 0; i < 4; i++) {
      const Rect row = buttonRect(kMinus[i]);
      tft.setTextColor(TFT_WHITE, kBlack);
      tft.setTextDatum(ML_DATUM);
      tft.drawString(kTitles[i], 16, row.y + row.h / 2, 2);
      drawButton(row, "-", kButtonEdge, TFT_WHITE, 4);
      drawButton(buttonRect(kPlus[i]), "+", kButtonEdge, TFT_WHITE, 4);
    }
    tft.setTextColor(TFT_WHITE, kBlack);
    tft.setTextDatum(ML_DATUM);
    tft.drawString("Auto start", 16, kAutoBreakRect.y + kAutoBreakRect.h / 2, 2);
    drawButton(kBackRect, "BACK", tft.color565(255, 255, 255), TFT_WHITE, 2);
    for (uint8_t& v : shown_) v = 255;
    autoShown_[0] = autoShown_[1] = 255;
  }

  // The two auto start switches: green border and ON, or grey border and OFF.
  const bool autos[2] = {view.autoBreak, view.autoFocus};
  for (int i = 0; i < 2; i++) {
    if (autoShown_[i] == static_cast<uint8_t>(autos[i])) continue;
    const char* name = i == 0 ? "BREAK" : "FOCUS";
    char text[12];
    snprintf(text, sizeof(text), "%s %s", name, autos[i] ? "ON" : "OFF");
    drawButton(i == 0 ? kAutoBreakRect : kAutoFocusRect, text, autos[i] ? tft.color565(46, 204, 113) : kButtonEdge,
               autos[i] ? static_cast<uint16_t>(TFT_WHITE) : kHint, 2);
    autoShown_[i] = static_cast<uint8_t>(autos[i]);
  }

  static const Button kMinus[4] = {Button::FocusDec, Button::ShortDec, Button::LongDec, Button::RoundsDec};
  static const Button kPlus[4] = {Button::FocusInc, Button::ShortInc, Button::LongInc, Button::RoundsInc};
  for (int i = 0; i < 4; i++) {
    if (shown_[i] == values[i]) continue;
    const Rect minus = buttonRect(kMinus[i]);
    const Rect plus = buttonRect(kPlus[i]);
    const int x0 = minus.x + minus.w;
    char text[12];
    if (i == 3) snprintf(text, sizeof(text), "%u", values[i]);
    else snprintf(text, sizeof(text), "%u min", values[i]);
    tft.setTextColor(TFT_WHITE, kBlack);
    tft.setTextDatum(MC_DATUM);
    tft.setTextPadding(plus.x - x0);
    tft.drawString(text, (x0 + plus.x) / 2, minus.y + minus.h / 2, 2);
    tft.setTextPadding(0);
    shown_[i] = values[i];
  }
}

void Renderer::drawStatsButton(bool show) {
  if (!show) {
    tft.fillRect(kStatsRect.x, kStatsRect.y, kStatsRect.w, kStatsRect.h, kBlack);
    return;
  }
  drawButton(kStatsRect, "STATS", kButtonEdge, kHint, 1);
}

void Renderer::renderStats(const StatsView& stats) {
  uint32_t key = stats.today * 31u + stats.total * 7u + (stats.hasDate ? 1u : 0u) + static_cast<uint32_t>(stats.todayColumn) * 3u;
  for (uint16_t c : stats.byWeekday) key = key * 131u + c;
  if (!first_ && key == statsKey_) return;
  statsKey_ = key;

  tft.fillScreen(kBlack);
  const uint16_t accent = tft.color565(255, 90, 54);

  tft.setTextColor(kHint, kBlack);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(0);
  tft.drawString(stats.hasDate ? "TODAY" : "TOTAL (NO CLOCK)", kScreenW / 2, 14, 2);

  char big[8];
  snprintf(big, sizeof(big), "%u", stats.hasDate ? stats.today : stats.total);
  tft.setFreeFont(&FreeSansBold18pt7b);
  tft.setTextColor(TFT_WHITE, kBlack);
  tft.drawString(big, kScreenW / 2, 50);
  tft.setTextColor(kHint, kBlack);
  tft.drawString(stats.hasDate && stats.today != 1 ? "pomodoros" : (stats.hasDate ? "pomodoro" : "pomodoros"), kScreenW / 2, 80, 2);

  if (stats.hasDate) {
    constexpr int kBars = DailyStats::kDays;
    constexpr int kBarW = 28, kGap = 12, kBase = 168, kMaxH = 50;
    const int x0 = (kScreenW - (kBars * kBarW + (kBars - 1) * kGap)) / 2;
    uint16_t maxCount = 0;
    for (uint16_t c : stats.byWeekday) if (c > maxCount) maxCount = c;
    static const char* const kDays[7] = {"S", "M", "T", "W", "T", "F", "S"};
    tft.setTextFont(1);  // the count above used a free font, which font 1 would reuse
    for (int i = 0; i < kBars; i++) {
      const int x = x0 + i * (kBarW + kGap);
      const int h = barHeight(stats.byWeekday[i], maxCount, kMaxH);
      const bool isToday = i == stats.todayColumn;
      tft.drawFastHLine(x, kBase, kBarW, kButtonEdge);
      if (h > 0) tft.fillRect(x, kBase - h, kBarW, h, isToday ? accent : kButtonEdge);
      if (stats.byWeekday[i] > 0) {
        char n[6];
        snprintf(n, sizeof(n), "%u", stats.byWeekday[i]);
        tft.setTextColor(TFT_WHITE, kBlack);
        tft.setTextDatum(BC_DATUM);
        tft.drawString(n, x + kBarW / 2, kBase - h - 1, 1);
      }
      tft.setTextColor(isToday ? TFT_WHITE : kHint, kBlack);
      tft.setTextDatum(TC_DATUM);
      tft.drawString(kDays[i], x + kBarW / 2, kBase + 4, 1);
    }
  }
  drawButton(kBackRect, "BACK", tft.color565(255, 255, 255), TFT_WHITE, 2);
}

void Renderer::drawGear(bool show) {
  if (!show) {
    tft.fillRect(kGearRect.x, kGearRect.y, kGearRect.w, kGearRect.h, kBlack);
    return;
  }
  drawButton(kGearRect, "SET", kButtonEdge, kHint, 2);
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

// Small clock inside the ring, under the countdown. Only shown while idle.
void Renderer::drawClock(const View& view) {
  tft.setTextFont(2);
  tft.setTextColor(kHint, kBlack);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(tft.textWidth("00:00") + 4);  // also erases the old text
  tft.drawString(view.clockText, kRing.cx, kRing.cy + 28, 2);
  tft.setTextPadding(0);
}

void Renderer::drawLabel(const View& view, uint16_t accent) {
  tft.setTextColor(accent, kBlack);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(160);
  tft.drawString(view.label, kScreenW / 2, 16, 2);
  tft.setTextPadding(0);
}

void Renderer::drawDots(const View& view, uint16_t accent) {
  tft.fillRect(0, 166, kScreenW, 20, kBlack);
  for (int i = 0; i < view.roundsTotal; i++) {
    const int x = kScreenW / 2 + static_cast<int>((i - (view.roundsTotal - 1) / 2.0f) * 18);
    if (i < view.completed) tft.fillCircle(x, 176, 5, accent);
    else tft.drawCircle(x, 176, 5, accent);
  }
}

void Renderer::drawButtons(const View& view, uint16_t accent) {
  const uint16_t toggleText = view.led == Led::Off ? static_cast<uint16_t>(TFT_WHITE) : accent;  // grey idle accent is too dim for text
  drawButton(kResetRect, "RESET", kButtonEdge, TFT_WHITE, 2);
  drawButton(kToggleRect, view.toggleLabel, accent, toggleText, 2);
  drawButton(kSkipRect, "SKIP", kButtonEdge, TFT_WHITE, 2);
}
