#include "CommandInbox.h"

#include "AppConfig.h"
#include "SensorValidator.h"

namespace {
// Hora só é aceita se for depois de 2024 e o fuso estiver entre -14h e +14h
constexpr int64_t MIN_CLOCK_MS = 1704067200000LL;

class Guard {
 public:
  explicit Guard(SemaphoreHandle_t lock) : lock(lock) { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }

 private:
  SemaphoreHandle_t lock;
};
}  // namespace

void CommandInbox::begin() {
  if (!lock) lock = xSemaphoreCreateMutex();
}

CommandInbox::Result CommandInbox::request(RequestType type, const char *componentCode) {
  if (!lock || type == RequestType::NONE) return Result::INVALID;
  Component component;
  if (!componentCode || !componentFromCode(componentCode, component)) {
    return Result::UNKNOWN_COMPONENT;
  }
  bool allowed = type == RequestType::TEST ? SensorValidator::testable(component)
                                           : SensorValidator::confirmable(component);
  if (!allowed) return Result::NOT_ALLOWED;

  Guard guard(lock);
  pendingType = type;
  pendingComponent = componentIndex(component);
  return Result::OK;
}

CommandInbox::Result CommandInbox::lamp(long zone, const char *mode, long percent) {
  if (!lock || !mode) return Result::INVALID;
  if (percent == DEFAULT_PERCENT) percent = Config::MANUAL_DEFAULT_PERCENT;

  uint8_t control;
  if (strcmp(mode, "auto") == 0) control = 0;
  else if (strcmp(mode, "off") == 0) control = 1;
  else if (strcmp(mode, "on") == 0) control = 2;
  else return Result::INVALID;
  if (zone < 1 || zone > ZONES || percent < 1 || percent > 100) return Result::INVALID;

  Guard guard(lock);
  LampCommand &cmd = lampCommands[zone - 1];
  cmd.pending = true;
  cmd.control = control;
  cmd.percent = static_cast<uint8_t>(percent);
  return Result::OK;
}

CommandInbox::Result CommandInbox::clock(int64_t epochMs, long tzMinutes) {
  if (!lock || epochMs < MIN_CLOCK_MS || tzMinutes < -14 * 60 || tzMinutes > 14 * 60) {
    return Result::INVALID;
  }
  Guard guard(lock);
  clockEpochMs = epochMs;
  clockTzMinutes = static_cast<int16_t>(tzMinutes);
  clockPending = true;
  return Result::OK;
}

void CommandInbox::streetReset() {
  if (!lock) return;
  Guard guard(lock);
  streetResetPending = true;
}

void CommandInbox::lampCheck() {
  if (!lock) return;
  Guard guard(lock);
  lampCheckPending = true;
}

CommandInbox::RequestType CommandInbox::takeRequest(Component &component) {
  if (!lock) return RequestType::NONE;
  Guard guard(lock);
  RequestType type = pendingType;
  component = static_cast<Component>(pendingComponent);
  pendingType = RequestType::NONE;
  return type;
}

void CommandInbox::takeLampCommands(LampCommand out[], uint8_t count) {
  if (!lock) return;
  Guard guard(lock);
  for (uint8_t z = 0; z < count && z < ZONES; z++) {
    out[z] = lampCommands[z];
    lampCommands[z].pending = false;
  }
}

bool CommandInbox::takeLampCheck() {
  if (!lock) return false;
  Guard guard(lock);
  bool pending = lampCheckPending;
  lampCheckPending = false;
  return pending;
}

bool CommandInbox::takeClock(int64_t &epochMs, int16_t &tzMinutes) {
  if (!lock) return false;
  Guard guard(lock);
  bool pending = clockPending;
  epochMs = clockEpochMs;
  tzMinutes = clockTzMinutes;
  clockPending = false;
  return pending;
}

bool CommandInbox::takeStreetReset() {
  if (!lock) return false;
  Guard guard(lock);
  bool pending = streetResetPending;
  streetResetPending = false;
  return pending;
}

const char *CommandInbox::resultMessage(Result result) {
  switch (result) {
    case Result::OK: return "ok";
    case Result::UNKNOWN_COMPONENT: return "componente desconhecido";
    case Result::NOT_ALLOWED: return "acao nao disponivel";
    default: return "comando invalido";
  }
}
