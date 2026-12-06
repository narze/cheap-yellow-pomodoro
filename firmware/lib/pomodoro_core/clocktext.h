#pragma once
// Formats the local time of day as "HH:MM" for the idle clock. Firmware only.
#include <stdint.h>

namespace pomodoro {

constexpr int64_t kMinValidEpoch = 1700000000;  // a clock before Nov 2023 was never set

// Fills out[6]. Returns false (and an empty string) when the clock is not set.
inline bool formatClock(int64_t epochSeconds, int32_t tzOffsetSeconds, char out[6]) {
  if (epochSeconds < kMinValidEpoch) {
    out[0] = '\0';
    return false;
  }
  const int64_t local = epochSeconds + tzOffsetSeconds;
  const int32_t secondOfDay = static_cast<int32_t>(((local % 86400) + 86400) % 86400);
  const int hour = secondOfDay / 3600;
  const int minute = (secondOfDay / 60) % 60;
  out[0] = static_cast<char>('0' + hour / 10);
  out[1] = static_cast<char>('0' + hour % 10);
  out[2] = ':';
  out[3] = static_cast<char>('0' + minute / 10);
  out[4] = static_cast<char>('0' + minute % 10);
  out[5] = '\0';
  return true;
}

}  // namespace pomodoro
