#pragma once
// Pure logic for the phone remote: command parsing, token check and the status JSON.
// The Arduino shell (src/remote_server.*) only moves HTTP requests in and out.
#include <stddef.h>

#include "app.h"

namespace pomodoro {

// "start", "pause", "reset" or "skip" (exact lower case) -> the timer event.
bool parseRemoteCommand(const char* name, Event& out);

// True only when both tokens are non-empty and equal. Takes the same time for any mismatch.
bool tokenMatches(const char* expected, const char* given);

// Writes the status JSON and returns its length, or 0 when `cap` is too small.
size_t buildStatusJson(const App& app, uint32_t now, char* buf, size_t cap);

}  // namespace pomodoro
