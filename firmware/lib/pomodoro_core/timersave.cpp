#include "timersave.h"

namespace pomodoro {

namespace {
constexpr uint8_t kMagic = 0xB7;
constexpr uint8_t kVersion = 1;
constexpr uint32_t kMaxRemainingMs = 6u * 3600u * 1000u;
constexpr uint8_t kMaxRound = 16;
}  // namespace

void toBytes(const SavedTimer& t, uint8_t out[kTimerBlobSize]) {
  out[0] = kMagic;
  out[1] = kVersion;
  out[2] = static_cast<uint8_t>(t.phase);
  out[3] = t.running ? 1 : 0;
  out[4] = t.round;
  for (int i = 0; i < 4; i++) out[5 + i] = static_cast<uint8_t>(t.remainingMs >> (8 * i));
  const uint64_t e = static_cast<uint64_t>(t.endsAtEpoch);
  for (int i = 0; i < 8; i++) out[9 + i] = static_cast<uint8_t>(e >> (8 * i));
}

bool fromBytes(const uint8_t* data, size_t len, SavedTimer& out) {
  if (data == nullptr || len != kTimerBlobSize) return false;
  if (data[0] != kMagic || data[1] != kVersion) return false;
  if (data[2] > static_cast<uint8_t>(Phase::LongBreak) || data[3] > 1) return false;
  if (data[4] < 1 || data[4] > kMaxRound) return false;
  uint32_t remaining = 0;
  for (int i = 0; i < 4; i++) remaining |= static_cast<uint32_t>(data[5 + i]) << (8 * i);
  if (remaining > kMaxRemainingMs) return false;
  uint64_t e = 0;
  for (int i = 0; i < 8; i++) e |= static_cast<uint64_t>(data[9 + i]) << (8 * i);
  out.phase = static_cast<Phase>(data[2]);
  out.running = data[3] == 1;
  out.round = data[4];
  out.remainingMs = remaining;
  out.endsAtEpoch = static_cast<int64_t>(e);
  return true;
}

}  // namespace pomodoro
