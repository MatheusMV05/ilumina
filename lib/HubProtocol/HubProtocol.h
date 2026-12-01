#pragma once

// Regras do protocolo com o hub, sem dependência do Arduino: testadas no PC
// (test/test_hub_protocol, pio test -e native).
#include <stddef.h>
#include <stdint.h>

namespace HubProtocol {

// O painel aberto envia {"type":"watch"} a cada 10 s; o poste fica no ritmo rápido
// até 30 s depois do último. Assim a franquia do broker só é gasta com alguém assistindo.
constexpr uint32_t WATCH_WINDOW_MS = 30000;

// Subtração sem sinal: continua certa quando o millis() dá a volta (~49 dias)
bool isWatched(uint32_t lastWatchMs, bool everWatched, uint32_t nowMs);

uint32_t stateIntervalMs(bool watched);   // 1 s assistindo, 5 min sem
uint32_t streetIntervalMs(bool watched);  // 5 s assistindo, 10 min sem

// "poste-" + 3 últimos bytes do MAC em hexadecimal minúsculo, ex.: poste-ab0c9e
void formatDeviceId(const uint8_t mac[6], char *out, size_t size);

// Próxima rede a tentar quando a de sinal mais forte falha (rodízio)
uint8_t nextNetwork(uint8_t current, uint8_t count);

// O MQTT espera a hora do NTP, mas só por 60 s: numa rede que bloqueia NTP o poste conecta assim mesmo
constexpr uint32_t NTP_DEADLINE_MS = 60000;
bool mayConnect(bool clockSynced, uint32_t wifiUpSinceMs, uint32_t nowMs);

}  // namespace HubProtocol
