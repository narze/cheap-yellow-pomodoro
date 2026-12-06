// Arduino shell for the CYD (ESP32-2432S028R). All behavior lives in lib/pomodoro_core.
// This file only wires hardware: touch in, display + LED + backlight out, flash storage, millis() as the clock.
#include <Arduino.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <SPI.h>
#include <WiFi.h>
#include <XPT2046_Touchscreen.h>
#include <time.h>

#include "app.h"
#include "backlight.h"
#include "clocksync.h"
#include "clocktext.h"
#include "remote_server.h"
#include "renderer.h"
#include "stats.h"
#include "tap.h"
#include "timersave.h"

// Wi-Fi is optional. Copy src/secrets.h.example to src/secrets.h to get the date (NTP) for daily stats.
// Without it the stats screen shows one total with no days.
#if __has_include("secrets.h")
#include "secrets.h"
#define HAVE_WIFI_SECRETS 1
// Define REMOTE_TOKEN in secrets.h to turn on the phone remote. Wi-Fi then stays on all the time
// (more power than the short NTP sync) and the board serves a control page at http://pomodoro.local/?k=<token>.
#ifdef REMOTE_TOKEN
#define HAVE_REMOTE 1
static_assert(sizeof(REMOTE_TOKEN) > 1, "REMOTE_TOKEN must not be empty");
#endif
#endif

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
constexpr int kBacklight = 21;
constexpr int kLdr = 34;
}  // namespace pins

// Raw XPT2046 range for landscape (rotation 1). Calibrate from the "touch raw=" serial log if taps land off.
constexpr int kRawXMin = 200, kRawXMax = 3700;
constexpr int kRawYMin = 240, kRawYMax = 3800;

constexpr uint8_t kBacklightChannel = 1;
constexpr uint32_t kLdrPeriodMs = 100;
constexpr uint32_t kLdrLogPeriodMs = 5000;
constexpr uint32_t kRestoreClockWaitMs = 5 * 60 * 1000;  // give up on a running save when the clock does not arrive
constexpr int32_t kTimezoneSeconds = 7 * 3600;  // Thailand (UTC+7), no daylight saving

// Raw LDR readings for a bright and a dark room. Check the "ldr=" serial log, then adjust.
// Backlight handles either wiring: the "bright" value may be below the "dark" one.
#ifndef LDR_BRIGHT_RAW
#define LDR_BRIGHT_RAW 300
#endif
#ifndef LDR_DARK_RAW
#define LDR_DARK_RAW 3000
#endif

SPIClass touchSpi(VSPI);
XPT2046_Touchscreen touch(pins::kTouchCs, pins::kTouchIrq);
Preferences prefs;
Renderer renderer;
App app;
TapDetector taps;
ClockSync clockSync;
#ifdef HAVE_REMOTE
RemoteServer remote;
#endif
Backlight backlight;
Phase lastPhase = Phase::Idle;
bool lastRunning = false;
bool wasPressed = false;  // logs raw coordinates once per touch, for calibration
bool swallowTap = false;  // a touch that woke the screen must not press a button
uint8_t lastLevel = 255;
uint32_t lastLdrAt = 0;
uint32_t lastLdrLogAt = 0;
uint32_t lastDayCheckAt = 0;
SavedTimer pendingTimer;  // the timer found in flash at boot, until it is restored
bool hasPendingTimer = false;
bool clockSeen = false;  // set once the wall clock is valid

void setLed(Led led) {
  digitalWrite(pins::kLedR, led == Led::Red ? LOW : HIGH);
  digitalWrite(pins::kLedG, led == Led::Green ? LOW : HIGH);
  digitalWrite(pins::kLedB, HIGH);
}

Config loadConfig() {
  const Config defaults;
  Config c;
  c.focus = prefs.getUInt("focus", defaults.focus);
  c.shortBreak = prefs.getUInt("short", defaults.shortBreak);
  c.longBreak = prefs.getUInt("long", defaults.longBreak);
  c.rounds = prefs.getUChar("rounds", defaults.rounds);
  c.autoBreak = prefs.getBool("autobrk", defaults.autoBreak);
  c.autoFocus = prefs.getBool("autofoc", defaults.autoFocus);
  return sanitized(c);  // never trust flash contents
}

void saveConfig(const Config& c) {
  prefs.putUInt("focus", c.focus);
  prefs.putUInt("short", c.shortBreak);
  prefs.putUInt("long", c.longBreak);
  prefs.putUChar("rounds", c.rounds);
  prefs.putBool("autobrk", c.autoBreak);
  prefs.putBool("autofoc", c.autoFocus);
  Serial.printf("config saved: focus=%us short=%us long=%us rounds=%u autoBreak=%d autoFocus=%d\n", c.focus, c.shortBreak,
                c.longBreak, c.rounds, c.autoBreak, c.autoFocus);
}

void loadStats() {
  uint8_t blob[DailyStats::kBlobSize];
  if (!prefs.isKey("stats") || prefs.getBytesLength("stats") != sizeof(blob)) return;  // isKey: no error log on first boot
  prefs.getBytes("stats", blob, sizeof(blob));
  Serial.printf("stats %s\n", app.loadStats(blob, sizeof(blob)) ? "loaded" : "ignored (bad data)");
}

void saveStats() {
  uint8_t blob[DailyStats::kBlobSize];
  app.stats().toBytes(blob);
  prefs.putBytes("stats", blob, sizeof(blob));
  Serial.printf("stats saved: day=%u today=%u\n", app.day(), app.stats().today(app.day()));
}

void loadPendingTimer() {
  uint8_t blob[kTimerBlobSize];
  if (!prefs.isKey("timer") || prefs.getBytesLength("timer") != sizeof(blob)) return;
  prefs.getBytes("timer", blob, sizeof(blob));
  hasPendingTimer = fromBytes(blob, sizeof(blob), pendingTimer);
  Serial.printf("timer in flash: %s\n", hasPendingTimer ? phaseName(pendingTimer.phase) : "ignored (bad data)");
}

void saveTimer(uint32_t now) {
  uint8_t blob[kTimerBlobSize];
  toBytes(app.snapshot(time(nullptr), now), blob);
  prefs.putBytes("timer", blob, sizeof(blob));
  Serial.println("timer saved");
}

bool clockIsSet() { return time(nullptr) >= kMinValidEpoch; }  // kMinValidEpoch: clocktext.h

// Wi-Fi is on only while it asks NTP for the time. The ESP32 keeps the clock after that.
#if defined(HAVE_WIFI_SECRETS) && !defined(HAVE_REMOTE)
void runClockSync(uint32_t now) {
  switch (clockSync.poll(now, clockIsSet())) {
    case SyncAction::Begin:
      Serial.println("clock sync: start");
      WiFi.mode(WIFI_STA);
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      configTime(kTimezoneSeconds, 0, "pool.ntp.org", "time.google.com");
      break;
    case SyncAction::Finish:
      Serial.printf("clock sync: done, epoch=%ld\n", static_cast<long>(time(nullptr)));
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
      break;
    case SyncAction::Abort:
      Serial.println("clock sync: timeout");
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
      break;
    case SyncAction::None:
      break;
  }
}
#endif

#ifdef HAVE_REMOTE
// Wi-Fi stays on. SNTP (started by configTime) keeps the clock right, so ClockSync is not used.
void startRemote() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("pomodoro");
  WiFi.setAutoReconnect(true);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t) {
    Serial.printf("wifi: connected, http://%s/\n", WiFi.localIP().toString().c_str());
    if (MDNS.begin("pomodoro")) MDNS.addService("http", "tcp", 80);
  }, ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  configTime(kTimezoneSeconds, 0, "pool.ntp.org", "time.google.com");
  remote.begin(&app, REMOTE_TOKEN);
  Serial.println("remote: on (http://pomodoro.local/?k=<token>)");
}
#endif

void updateDay() {
  char text[6];
  formatClock(time(nullptr), kTimezoneSeconds, text);  // empty text while the clock is not set
  app.setClockText(text);
  if (!clockIsSet()) return;
  const uint32_t day = dayFromEpoch(time(nullptr), kTimezoneSeconds);
  if (day != app.day()) {
    app.setDay(day);
    Serial.printf("day=%u\n", day);
  }
}

// A paused or idle save comes back at once. A running one needs the wall clock (NTP) to know how long the power was off.
void restoreTimer(uint32_t now) {
  if (!hasPendingTimer) return;
  if (pendingTimer.running && !clockIsSet()) {
    if (now < kRestoreClockWaitMs) return;
    Serial.println("timer restore: no clock after 5 min, giving up");
    hasPendingTimer = false;
    return;
  }
  updateDay();  // stats of a pomodoro that ended while off go to the right day
  Serial.printf("timer restore: %s\n", app.restore(pendingTimer, time(nullptr), now) ? "ok" : "skipped");
  hasPendingTimer = false;
}

// A timer started before the clock was known was saved as paused. Save it again as soon as the clock is valid.
void saveTimerWhenClockArrives(uint32_t now) {
  if (clockSeen || !clockIsSet()) return;
  clockSeen = true;
  if (!hasPendingTimer && app.state().running) saveTimer(now);
}

void setBacklight(uint8_t level) {
  if (level == lastLevel) return;
  lastLevel = level;
  ledcWrite(kBacklightChannel, level);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nCYD Pomodoro boot");

  pinMode(pins::kLedR, OUTPUT);
  pinMode(pins::kLedG, OUTPUT);
  pinMode(pins::kLedB, OUTPUT);
  setLed(Led::Off);

#ifdef DEBUG_COLD_CLOCK
  { struct timeval tv = {0, 0}; settimeofday(&tv, nullptr); }  // simulate a power cut: the clock is lost
#endif
  prefs.begin("pomodoro", false);
  app = App(loadConfig());
  loadStats();
  loadPendingTimer();

  touchSpi.begin(pins::kTouchClk, pins::kTouchMiso, pins::kTouchMosi, pins::kTouchCs);
  touch.begin(touchSpi);
  touch.setRotation(1);

  renderer.begin();  // TFT_eSPI switches the backlight pin on; PWM takes over below
  ledcSetup(kBacklightChannel, 5000, 8);
  ledcAttachPin(pins::kBacklight, kBacklightChannel);
  ledcWrite(kBacklightChannel, 255);

  Backlight::Params bp;
  bp.ldrBright = LDR_BRIGHT_RAW;
  bp.ldrDark = LDR_DARK_RAW;
  backlight = Backlight(bp);
  backlight.touch(millis());
  analogSetPinAttenuation(pins::kLdr, ADC_11db);
  backlight.sampleLdr(analogRead(pins::kLdr));

#ifdef HAVE_REMOTE
  startRemote();
#endif
  Serial.println("ready");
}

void loop() {
  const uint32_t now = millis();

  const bool pressed = touch.tirqTouched() && touch.touched();
  int x = 0, y = 0;
  if (pressed) {
    const TS_Point p = touch.getPoint();
    x = constrain(map(p.x, kRawXMin, kRawXMax, 0, kScreenW - 1), 0, kScreenW - 1);
    y = constrain(map(p.y, kRawYMin, kRawYMax, 0, kScreenH - 1), 0, kScreenH - 1);
    if (!wasPressed) {
      Serial.printf("touch raw=%d,%d z=%d\n", p.x, p.y, p.z);
      swallowTap = backlight.asleep(now, app.state().running);
    }
    backlight.touch(now);
  }
  wasPressed = pressed;

  int tapX = 0, tapY = 0;
  if (taps.update(pressed, x, y, now, tapX, tapY)) {
    if (swallowTap) {
      swallowTap = false;
      Serial.println("tap woke the screen");
    } else {
      const Tap tap = app.onTouch(tapX, tapY, now);
      Serial.printf("tap x=%d y=%d event=%d action=%d\n", tapX, tapY, static_cast<int>(tap.event), static_cast<int>(tap.action));
    }
  }

#ifdef HAVE_REMOTE
  remote.handle();
  if (remote.takeCommand()) backlight.touch(now);  // a command from the phone wakes the screen
#endif
  restoreTimer(now);
  saveTimerWhenClockArrives(now);
  app.tick(now);
  if (app.takeTimerChanged()) saveTimer(now);
  if (app.takeConfigChanged()) saveConfig(app.config());
  if (app.takeStatsChanged()) saveStats();
#if defined(HAVE_WIFI_SECRETS) && !defined(HAVE_REMOTE)
  runClockSync(now);
#endif
  if (now - lastDayCheckAt >= 1000) {
    lastDayCheckAt = now;
    updateDay();
  }

  const View view = app.view(now);
  if (view.phase != lastPhase || view.running != lastRunning) {
    Serial.printf("phase=%s running=%d time=%s\n", phaseName(view.phase), view.running, view.timeText);
    // A phase that waits for START (auto start off) must be seen: wake a dimmed or dark screen.
    if (view.phase != lastPhase && !view.running && view.phase != Phase::Idle) backlight.touch(now);
    lastPhase = view.phase;
    lastRunning = view.running;
  }

  if (now - lastLdrAt >= kLdrPeriodMs) {
    lastLdrAt = now;
    const int raw = analogRead(pins::kLdr);
    backlight.sampleLdr(raw);
    if (now - lastLdrLogAt >= kLdrLogPeriodMs) {
      lastLdrLogAt = now;
      Serial.printf("ldr=%d backlight=%u\n", raw, backlight.level(now, view.running));
    }
  }
  setBacklight(backlight.level(now, view.running));

  setLed(view.led);
  renderer.render(view, app.statsView());
  delay(5);
}
