#pragma once
// The running timer as a small flash blob, so the board continues after a power cut.
// A running phase is stored as a real end time (epoch seconds), not as millis(), because millis() restarts at boot.
// Layout (17 bytes): magic, version, phase, running, round, remainingMs u32 LE, endsAtEpoch i64 LE.
#include <stddef.h>
#include <stdint.h>

#include "pomodoro.h"

namespace pomodoro {

constexpr size_t kTimerBlobSize = 17;

struct SavedTimer {
  Phase phase = Phase::Idle;
  bool running = false;
  uint8_t round = 1;
  uint32_t remainingMs = 0;  // used while not running
  int64_t endsAtEpoch = 0;   // used while running
};

void toBytes(const SavedTimer& timer, uint8_t out[kTimerBlobSize]);
// False for a blob of the wrong size or with a value out of range. `out` is not changed then.
bool fromBytes(const uint8_t* data, size_t len, SavedTimer& out);

}  // namespace pomodoro
