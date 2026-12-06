#include "remote_server.h"

#include <Arduino.h>
#include <WebServer.h>

#include "remote.h"
#include "remote_page.h"

using namespace pomodoro;

namespace {
WebServer server(80);
}

bool RemoteServer::authorized() {
  const String key = server.arg("k");
  if (tokenMatches(token_, key.c_str())) return true;
  server.send(403, "text/plain", "forbidden");
  return false;
}

void RemoteServer::sendStatus() {
  if (!authorized()) return;
  char buf[320];
  if (buildStatusJson(*app_, millis(), buf, sizeof(buf)) == 0) {
    server.send(500, "text/plain", "status too long");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", buf);
}

void RemoteServer::onCommand() {
  if (!authorized()) return;
  Event event = Event::None;
  const String name = server.arg("c");
  if (!parseRemoteCommand(name.c_str(), event)) {
    server.send(400, "text/plain", "unknown command");
    return;
  }
  app_->handle(event, millis());
  commandApplied_ = true;
  Serial.printf("remote command: %s\n", name.c_str());
  server.send(200, "application/json", "{\"ok\":true}");
}

void RemoteServer::begin(App* app, const char* token) {
  app_ = app;
  token_ = token;
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", kRemotePage); });
  server.on("/api/status", HTTP_GET, [this] { sendStatus(); });
  server.on("/api/cmd", HTTP_POST, [this] { onCommand(); });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  server.begin();
}

void RemoteServer::handle() { server.handleClient(); }

bool RemoteServer::takeCommand() {
  if (!commandApplied_) return false;
  commandApplied_ = false;
  return true;
}
