#pragma once

#include <Arduino.h>

#include "Components.h"

// Caixa de entrada dos pedidos que chegam de fora para o loop principal.
// Duas origens escrevem aqui: o painel local (HTTP, DashboardServer) e o hub central
// (MQTT, ConnectivityManager). As duas passam pela mesma validação, então um comando
// remoto nunca faz algo que o painel local não poderia fazer.
// Thread-safe: as tarefas de rede (núcleo 0) escrevem, o loop (núcleo 1) retira.
class CommandInbox {
 public:
  enum class RequestType : uint8_t { NONE, TEST, CONFIRM };
  enum class Result : uint8_t { OK, INVALID, UNKNOWN_COMPONENT, NOT_ALLOWED };

  struct LampCommand {
    bool pending = false;
    uint8_t control = 0;  // ZoneControl
    uint8_t percent = 100;
  };

  static constexpr uint8_t ZONES = 4;
  static constexpr long DEFAULT_PERCENT = INT32_MIN;  // sem brilho informado: Config::MANUAL_DEFAULT_PERCENT

  void begin();

  // Escrita, chamada pelas tarefas de rede
  Result request(RequestType type, const char *componentCode);
  // zone 1..4, mode "auto" | "off" | "on", percent 1..100 ou DEFAULT_PERCENT
  Result lamp(long zone, const char *mode, long percent);
  Result clock(int64_t epochMs, long tzMinutes);
  void streetReset();
  void lampCheck();

  // Leitura, chamada pelo loop principal: cada take* devolve e limpa o pedido
  RequestType takeRequest(Component &component);
  void takeLampCommands(LampCommand out[], uint8_t count);
  bool takeLampCheck();
  bool takeClock(int64_t &epochMs, int16_t &tzMinutes);
  bool takeStreetReset();

  static const char *resultMessage(Result result);

 private:
  SemaphoreHandle_t lock = nullptr;

  RequestType pendingType = RequestType::NONE;
  uint8_t pendingComponent = 0;
  LampCommand lampCommands[ZONES];
  bool lampCheckPending = false;
  bool clockPending = false;
  int64_t clockEpochMs = 0;
  int16_t clockTzMinutes = 0;
  bool streetResetPending = false;
};
