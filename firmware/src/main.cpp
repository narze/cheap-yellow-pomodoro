// Arduino shell for the CYD (ESP32-2432S028R). All behavior lives in lib/pomodoro_core.
// This file only wires hardware: touch in, display + LED out, millis() as the clock.
#include <Arduino.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>

#include "app.h"
#include "renderer.h"
#include "tap.h"

using namespace pomodoro;

namespace pins {
constexpr int kTouchCs = 33;
constexpr int kTouchIrq = 36;
constexpr int kTouchClk = 25;
constexpr int kTouchMosi = 32;
constexpr int kTouchMiso = 39;
constexpr int kLedR = 4;  // active low
constexpr int kLedG = 16;
constexpr int kLedB = 17;
}  // namespace pins

// Raw XPT2046 range for landscape (rotation 1). Calibrate from the "raw=" serial log if taps land off.
constexpr int kRawXMin = 200, kRawXMax = 3700;
constexpr int kRawYMin = 240, kRawYMax = 3800;

SPIClass touchSpi(VSPI);
XPT2046_Touchscreen touch(pins::kTouchCs, pins::kTouchIrq);
Renderer renderer;
App app;
TapDetector taps;
Phase lastPhase = Phase::Idle;
bool lastRunning = false;
bool wasPressed = false;  // logs raw coordinates once per touch, for calibration

void setLed(Led led) {
  digitalWrite(pins::kLedR, led == Led::Red ? LOW : HIGH);
  digitalWrite(pins::kLedG, led == Led::Green ? LOW : HIGH);
  digitalWrite(pins::kLedB, HIGH);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nCYD Pomodoro boot");

  pinMode(pins::kLedR, OUTPUT);
  pinMode(pins::kLedG, OUTPUT);
  pinMode(pins::kLedB, OUTPUT);
  setLed(Led::Off);

  touchSpi.begin(pins::kTouchClk, pins::kTouchMiso, pins::kTouchMosi, pins::kTouchCs);
  touch.begin(touchSpi);
  touch.setRotation(1);

  renderer.begin(app.config());
  Serial.println("ready");
}

void loop() {
  const uint32_t now = millis();

  const bool pressed = touch.tirqTouched() && touch.touched();
  int x = 0, y = 0;
  if (pressed) {
    const TS_Point p = touch.getPoint();
    if (!wasPressed) Serial.printf("touch raw=%d,%d z=%d\n", p.x, p.y, p.z);
    x = constrain(map(p.x, kRawXMin, kRawXMax, 0, kScreenW - 1), 0, kScreenW - 1);
    y = constrain(map(p.y, kRawYMin, kRawYMax, 0, kScreenH - 1), 0, kScreenH - 1);
  }

  wasPressed = pressed;

  int tapX = 0, tapY = 0;
  if (taps.update(pressed, x, y, now, tapX, tapY)) {
    const Event event = app.onTouch(tapX, tapY, now);
    Serial.printf("tap x=%d y=%d event=%d\n", tapX, tapY, static_cast<int>(event));
  }

  app.tick(now);
  const View view = app.view(now);
  if (view.phase != lastPhase || view.running != lastRunning) {
    Serial.printf("phase=%s running=%d time=%s\n", phaseName(view.phase), view.running, view.timeText);
    lastPhase = view.phase;
    lastRunning = view.running;
  }
  setLed(view.led);
  renderer.render(view, app.config());
  delay(5);
}
