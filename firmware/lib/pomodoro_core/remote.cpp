#include "remote.h"

#include <stdio.h>
#include <string.h>

namespace pomodoro {

bool parseRemoteCommand(const char* name, Event& out) {
  if (!name) return false;
  if (strcmp(name, "start") == 0) out = Event::Start;
  else if (strcmp(name, "pause") == 0) out = Event::Pause;
  else if (strcmp(name, "reset") == 0) out = Event::Reset;
  else if (strcmp(name, "skip") == 0) out = Event::Skip;
  else return false;
  return true;
}

bool tokenMatches(const char* expected, const char* given) {
  if (!expected || !given || !expected[0] || !given[0]) return false;
  const size_t a = strlen(expected);
  const size_t b = strlen(given);
  unsigned diff = a == b ? 0u : 1u;
  for (size_t i = 0; i < a; i++) {
    const char g = i < b ? given[i] : 0;
    diff |= static_cast<unsigned>(expected[i] ^ g);
  }
  return diff == 0;
}

size_t buildStatusJson(const App& app, uint32_t now, char* buf, size_t cap) {
  const View v = app.view(now);
  const StatsView s = app.statsView();
  // Every string below is fixed ASCII without quotes, so no escaping is needed.
  int n = snprintf(buf, cap,
                         "{\"phase\":\"%s\",\"running\":%s,\"timeText\":\"%s\",\"label\":\"%s\","
                         "\"toggleLabel\":\"%s\",\"round\":%u,\"roundsTotal\":%u,\"completed\":%u,"
                         "\"remainingMs\":%lu,\"totalMs\":%lu,\"pomodoros\":%u,\"screen\":\"%s\",\"clock\":\"%s\",",
                         phaseName(v.phase), v.running ? "true" : "false", v.timeText, v.label, v.toggleLabel,
                         static_cast<unsigned>(v.round), static_cast<unsigned>(v.roundsTotal), static_cast<unsigned>(v.completed),
                         static_cast<unsigned long>(v.remainingMs), static_cast<unsigned long>(v.totalMs),
                         static_cast<unsigned>(s.hasDate ? s.today : s.total), screenName(v.screen), v.clockText);
  if (n < 0 || static_cast<size_t>(n) >= cap) return 0;
  // Stats for the phone's stats screen. `week` is Sunday first, like the board's chart.
  size_t used = static_cast<size_t>(n);
  n = snprintf(buf + used, cap - used, "\"hasDate\":%s,\"today\":%u,\"total\":%u,\"todayColumn\":%d,\"week\":[",
               s.hasDate ? "true" : "false", static_cast<unsigned>(s.today), static_cast<unsigned>(s.total), s.todayColumn);
  if (n < 0 || static_cast<size_t>(n) >= cap - used) return 0;
  used += static_cast<size_t>(n);
  for (int i = 0; i < 7; i++) {
    n = snprintf(buf + used, cap - used, "%s%u", i ? "," : "", static_cast<unsigned>(s.byWeekday[i]));
    if (n < 0 || static_cast<size_t>(n) >= cap - used) return 0;
    used += static_cast<size_t>(n);
  }
  n = snprintf(buf + used, cap - used, "]}");
  if (n < 0 || static_cast<size_t>(n) >= cap - used) return 0;
  return used + static_cast<size_t>(n);
}

}  // namespace pomodoro
