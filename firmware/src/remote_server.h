#pragma once
// HTTP side of the phone remote. Needs Wi-Fi up. All decisions live in lib/pomodoro_core/remote.*.
//   GET  /                  the control page (no token needed, it holds no data)
//   GET  /api/status?k=T    status JSON
//   POST /api/cmd?k=T&c=start|pause|reset|skip
#include "app.h"

class RemoteServer {
 public:
  void begin(pomodoro::App* app, const char* token);
  void handle();  // call every loop
  // True once after a command was applied. The shell then wakes the backlight.
  bool takeCommand();

 private:
  bool authorized();
  void sendStatus();
  void onCommand();
  pomodoro::App* app_ = nullptr;
  const char* token_ = "";
  bool commandApplied_ = false;
};
