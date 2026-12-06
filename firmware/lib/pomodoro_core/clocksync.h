#pragma once
// Decides when to connect to Wi-Fi and ask NTP for the time.
// Pure logic: poll it every loop with millis() and whether the system clock is set now.
// It never touches Wi-Fi itself, so it runs in native tests.
#include <stdint.h>

namespace pomodoro {

enum class SyncAction { None, Begin, Finish, Abort };

class ClockSync {
 public:
  static constexpr uint32_t kTimeoutMs = 30u * 1000u;           // give up on one attempt
  static constexpr uint32_t kRetryMs = 10u * 60u * 1000u;       // wait after a failed attempt
  static constexpr uint32_t kResyncMs = 12u * 3600u * 1000u;    // wait after a good attempt

  // Begin: start Wi-Fi + NTP. Finish: time is set, stop Wi-Fi. Abort: timeout, stop Wi-Fi.
  SyncAction poll(uint32_t now, bool timeSet) {
    if (syncing_) {
      if (timeSet) {
        syncing_ = false;
        nextAt_ = now + kResyncMs;
        return SyncAction::Finish;
      }
      if (static_cast<int32_t>(now - startedAt_) >= static_cast<int32_t>(kTimeoutMs)) {
        syncing_ = false;
        nextAt_ = now + kRetryMs;
        return SyncAction::Abort;
      }
      return SyncAction::None;
    }
    if (!scheduled_ || static_cast<int32_t>(now - nextAt_) >= 0) {
      scheduled_ = true;
      syncing_ = true;
      startedAt_ = now;
      return SyncAction::Begin;
    }
    return SyncAction::None;
  }

 private:
  bool scheduled_ = false;  // false until the first attempt: it is due at once
  bool syncing_ = false;
  uint32_t startedAt_ = 0;
  uint32_t nextAt_ = 0;
};

}  // namespace pomodoro
