#pragma once
// Pomodoros per day for the last 7 days, with a flash-friendly byte format.
// A "day" is a number of local days since 1970-01-01 (see dayFromEpoch). Firmware only.
#include <stddef.h>
#include <stdint.h>

namespace pomodoro {

// Local day number for a Unix time. Times before 1970 give 0 ("no clock yet").
uint32_t dayFromEpoch(int64_t epochSeconds, int32_t tzOffsetSeconds);
// 0 = Monday ... 6 = Sunday. Day 0 (1970-01-01) was a Thursday.
int weekdayFromDay(uint32_t day);

// Bar height in pixels for a chart. A day with any pomodoro gets at least 2 px.
int barHeight(uint16_t count, uint16_t maxCount, int maxPixels);

class DailyStats {
 public:
  static constexpr int kDays = 7;
  static constexpr size_t kBlobSize = 2 + kDays * 6;  // magic, version, 7 x (day u32, count u16)

  // Adds `n` pomodoros to `day`. A day older than the newest recorded day counts into the newest
  // (the clock must have jumped back).
  void record(uint32_t day, uint16_t n = 1);
  uint16_t today(uint32_t day) const;
  // Counts for day-6 ... day, oldest first. Days without data are 0.
  void week(uint32_t day, uint16_t out[kDays]) const;

  void toBytes(uint8_t out[kBlobSize]) const;
  // Returns false and keeps the current data when the blob is not valid.
  bool fromBytes(const uint8_t* data, size_t len);

 private:
  struct Slot {
    uint32_t day = 0;
    uint16_t count = 0;  // 0 = empty
  };
  Slot slots_[kDays];
};

}  // namespace pomodoro
