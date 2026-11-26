#include "DashboardServer.h"

#include "DashboardPage.h"

namespace {
constexpr uint32_t TASK_STACK_BYTES = 8192;
constexpr uint32_t TASK_PERIOD_MS = 5;
constexpr BaseType_t WEB_CORE = 0;

char responseBuffer[Config::DASHBOARD_JSON_SIZE];
char streetBuffer[Config::STREET_JSON_SIZE];
}  // namespace

void DashboardServer::begin(CommandInbox &commands) {
  if (!DASHBOARD_ENABLED) return;

  inbox = &commands;
  lock = xSemaphoreCreateMutex();
  server.on("/", HTTP_GET, [this] { handleRoot(); });
  server.on("/api/state", HTTP_GET, [this] { handleState(); });
  server.on("/api/test", HTTP_POST, [this] { handleRequest(CommandInbox::RequestType::TEST); });
  server.on("/api/confirm", HTTP_POST, [this] { handleRequest(CommandInbox::RequestType::CONFIRM); });
  server.on("/api/street", HTTP_GET, [this] { handleStreet(); });
  server.on("/api/time", HTTP_POST, [this] { handleTime(); });
  server.on("/api/street/reset", HTTP_POST, [this] { handleStreetReset(); });
  server.on("/api/lamp", HTTP_POST, [this] { handleLamp(); });
  server.on("/api/lamps/check", HTTP_POST, [this] { handleLampCheck(); });
  server.onNotFound([this] { server.send(404, "text/plain", "Nao encontrado"); });
  server.begin();
  running = true;

  xTaskCreatePinnedToCore(taskEntry, "web", TASK_STACK_BYTES, this, 1, nullptr, WEB_CORE);
}

void DashboardServer::taskEntry(void *arg) {
  auto *self = static_cast<DashboardServer *>(arg);
  for (;;) {
    self->server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(TASK_PERIOD_MS));
  }
}

void DashboardServer::setState(const char *json) {
  if (!running) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(state, json, sizeof(state));
  xSemaphoreGive(lock);
}

void DashboardServer::handleRoot() {
  // Página já comprimida no build (web/scripts/embed.mjs); todo navegador atual aceita gzip
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", reinterpret_cast<const char *>(DASHBOARD_HTML_GZ),
                DASHBOARD_HTML_GZ_LEN);
}

void DashboardServer::handleState() {
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(responseBuffer, state, sizeof(responseBuffer));
  xSemaphoreGive(lock);

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", responseBuffer);
}

void DashboardServer::reply(CommandInbox::Result result) {
  if (result == CommandInbox::Result::OK) {
    server.send(202, "application/json", "{\"ok\":true}");
    return;
  }
  char body[96];
  snprintf(body, sizeof(body), "{\"ok\":false,\"error\":\"%s\"}", CommandInbox::resultMessage(result));
  server.send(400, "application/json", body);
}

void DashboardServer::handleRequest(CommandInbox::RequestType type) {
  reply(inbox->request(type, server.arg("c").c_str()));
}

void DashboardServer::setStreet(const char *json) {
  if (!running) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(street, json, sizeof(street));
  xSemaphoreGive(lock);
}

void DashboardServer::handleStreet() {
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(streetBuffer, street, sizeof(streetBuffer));
  xSemaphoreGive(lock);

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", streetBuffer);
}

void DashboardServer::handleTime() {
  int64_t ms = atoll(server.arg("ms").c_str());
  long tz = server.arg("tz").toInt();
  CommandInbox::Result result = inbox->clock(ms, tz);
  if (result != CommandInbox::Result::OK) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"hora invalida\"}");
    return;
  }
  reply(result);
}

void DashboardServer::handleStreetReset() {
  inbox->streetReset();
  reply(CommandInbox::Result::OK);
}

void DashboardServer::handleLamp() {
  long zone = server.arg("z").toInt();
  long pct = server.hasArg("pct") ? server.arg("pct").toInt() : CommandInbox::DEFAULT_PERCENT;
  reply(inbox->lamp(zone, server.arg("mode").c_str(), pct));
}

void DashboardServer::handleLampCheck() {
  inbox->lampCheck();
  reply(CommandInbox::Result::OK);
}
