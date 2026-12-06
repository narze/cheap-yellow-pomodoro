#include "stats.h"

namespace pomodoro {

namespace {
constexpr uint8_t kMagic = 0xA5;
constexpr uint8_t kVersion = 1;
constexpr uint16_t kMaxCount = 9999;
}  // namespace

uint32_t dayFromEpoch(int64_t epochSeconds, int32_t tzOffsetSeconds) {
  const int64_t local = epochSeconds + tzOffsetSeconds;
  return local < 0 ? 0u : static_cast<uint32_t>(local / 86400);
}

int weekdayFromDay(uint32_t day) { return static_cast<int>((day + 3u) % 7u); }

int barHeight(uint16_t count, uint16_t maxCount, int maxPixels) {
  if (count == 0 || maxCount == 0) return 0;
  const int h = static_cast<int>((static_cast<uint32_t>(count) * static_cast<uint32_t>(maxPixels)) / maxCount);
  return h < 2 ? 2 : h;
}

void DailyStats::record(uint32_t day, uint16_t n) {
  uint32_t newest = 0;
  for (const Slot& s : slots_) {
    if (s.count > 0 && s.day > newest) newest = s.day;
  }
  if (day < newest) day = newest;

  Slot* target = nullptr;
  for (Slot& s : slots_) {
    if (s.count > 0 && s.day == day) target = &s;
  }
  if (!target) {
    for (Slot& s : slots_) {
      if (s.count == 0) {
        target = &s;
        break;
      }
    }
  }
  if (!target) {  // full: replace the oldest day
    target = &slots_[0];
    for (Slot& s : slots_) {
      if (s.day < target->day) target = &s;
    }
  }
  if (target->count == 0 || target->day != day) {
    target->day = day;
    target->count = 0;
  }
  const uint32_t sum = static_cast<uint32_t>(target->count) + n;
  target->count = sum > kMaxCount ? kMaxCount : static_cast<uint16_t>(sum);
}

uint16_t DailyStats::today(uint32_t day) const {
  for (const Slot& s : slots_) {
    if (s.count > 0 && s.day == day) return s.count;
  }
  return 0;
}

void DailyStats::week(uint32_t day, uint16_t out[kDays]) const {
  for (int i = 0; i < kDays; i++) {
    const uint32_t back = static_cast<uint32_t>(kDays - 1 - i);
    out[i] = day >= back ? today(day - back) : 0;
  }
}

void DailyStats::toBytes(uint8_t out[kBlobSize]) const {
  out[0] = kMagic;
  out[1] = kVersion;
  size_t at = 2;
  for (const Slot& s : slots_) {
    for (int b = 0; b < 4; b++) out[at++] = static_cast<uint8_t>(s.day >> (8 * b));
    out[at++] = static_cast<uint8_t>(s.count);
    out[at++] = static_cast<uint8_t>(s.count >> 8);
  }
}

bool DailyStats::fromBytes(const uint8_t* data, size_t len) {
  if (!data || len != kBlobSize || data[0] != kMagic || data[1] != kVersion) return false;
  Slot loaded[kDays];
  size_t at = 2;
  for (Slot& s : loaded) {
    uint32_t day = 0;
    for (int b = 0; b < 4; b++) day |= static_cast<uint32_t>(data[at++]) << (8 * b);
    const uint16_t count = static_cast<uint16_t>(data[at] | (data[at + 1] << 8));
    at += 2;
    if (count > kMaxCount) return false;
    s.day = day;
    s.count = count;
  }
  for (int i = 0; i < kDays; i++) slots_[i] = loaded[i];
  return true;
}

}  // namespace pomodoro
