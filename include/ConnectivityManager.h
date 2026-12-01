#pragma once

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiMulti.h>

#include <functional>

#include "AppConfig.h"
#include "CommandInbox.h"

// Gerencia Wi-Fi (WiFiMulti: a primeira rede conhecida ao alcance), NTP e MQTT com TLS
// numa tarefa própria (núcleo 0), para que conexões
// lentas ou quedas de rede nunca travem o controle da iluminação no loop.
// Não controla LEDs: comandos vindos do hub vão para a CommandInbox, que valida
// e entrega ao loop principal, exatamente como os do painel local.
//
// Tópicos (prefixo public-lighting/{DEVICE_ID}/):
//   telemetry     publica  resumo da especificação, a cada TELEMETRY_INTERVAL_MS
//   status        publica  saúde dos componentes, a cada STATUS_INTERVAL_MS
//   state         publica  estado completo do painel (mesmo JSON de GET /api/state), retido
//   street        publica  estatísticas da rua (mesmo JSON de GET /api/street), retido
//   availability  publica  "online" / "offline" (testamento do broker), retido
//   cmd           assina   comandos do hub, ex.: {"type":"lamp","z":1,"mode":"on","pct":80}
class ConnectivityManager {
 public:
  void begin(CommandInbox &inbox);

  bool wifiConfigured() const { return configured; }
  bool mqttConfigured() const { return mqttEnabled; }
  bool wifiConnected() const { return wifiUp; }
  bool mqttConnected() const { return mqttUp; }
  uint32_t wifiStartedMs() const { return wifiStartMs; }
  // DEVICE_ID do secrets.h ou "poste-" + final do MAC; nome do poste nos tópicos e no hub
  const char *deviceId() const { return id; }
  // Rede em que está conectado (vazio se desconectado)
  const char *wifiSsid() const { return ssid; }
  // Hora acertada por NTP (o MQTT espera por ela até 60 s; este core não valida datas de certificado)
  bool clockSynced() const;
  // Chamado na tarefa de rede quando o painel do hub envia {"type":"watch"}
  void onWatch(std::function<void(uint32_t nowMs)> callback) { watchCallback = callback; }

  // Enfileira a última mensagem de cada tipo; é descartada se estiver offline
  void publishTelemetry(const char *json);
  void publishStatus(const char *json);
  void publishState(const char *json);
  void publishStreet(const char *json);

 private:
  enum Slot : uint8_t { TELEMETRY, STATUS, STATE, STREET, SLOT_COUNT };

  struct Outbox {
    char topic[96];
    char *buffer;
    size_t size;
    bool retained;
    bool pending;
  };

  static void taskEntry(void *arg);
  void taskLoop();
  void handleWifi(uint32_t now);
  void handleMqtt(uint32_t now);
  void flushPending();
  void queue(Slot slot, const char *json);
  void onMessage(char *topic, uint8_t *payload, unsigned int length);

  WiFiMulti wifiMulti;
  WiFiClientSecure wifiClient;
  PubSubClient mqtt{wifiClient};
  std::function<void(uint32_t)> watchCallback;
  SemaphoreHandle_t lock = nullptr;
  CommandInbox *inbox = nullptr;

  bool configured = false;
  bool mqttEnabled = false;
  volatile bool wifiUp = false;
  volatile bool mqttUp = false;

  uint32_t wifiStartMs = 0;
  uint32_t lastWifiAttemptMs = 0;
  uint32_t lastMqttAttemptMs = 0;
  uint32_t lastNtpLogMs = 0;
  uint8_t fallbackNetwork = 0;
  uint32_t wifiUpSinceMs = 0;
  bool ntpStarted = false;

  char id[32] = "";
  char ssid[33] = "";

  char topicAvailability[96] = "";
  char topicCommand[96] = "";

  static constexpr size_t SMALL_MESSAGE_SIZE = 768;
  char telemetryBuffer[SMALL_MESSAGE_SIZE] = "";
  // 12 componentes com código, rótulo, nota e conexão (~200 bytes cada): cortar geraria JSON inválido
  static constexpr size_t STATUS_MESSAGE_SIZE = 4096;
  char statusBuffer[STATUS_MESSAGE_SIZE] = "";
  char stateBuffer[Config::STATE_JSON_SIZE] = "";
  char streetBuffer[Config::STREET_JSON_SIZE] = "";

  Outbox outbox[SLOT_COUNT] = {
      {"", telemetryBuffer, sizeof(telemetryBuffer), false, false},
      {"", statusBuffer, sizeof(statusBuffer), true, false},
      {"", stateBuffer, sizeof(stateBuffer), true, false},
      {"", streetBuffer, sizeof(streetBuffer), true, false},
  };
};
