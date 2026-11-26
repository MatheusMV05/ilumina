#include "ConnectivityManager.h"

#include <ArduinoJson.h>

namespace {
constexpr uint32_t TASK_STACK_BYTES = 6144;
constexpr uint32_t TASK_PERIOD_MS = 50;
constexpr BaseType_t NETWORK_CORE = 0;  // o loop do Arduino roda no núcleo 1

// Cópia da mensagem fora do lock: publicar pode demorar e não pode segurar o loop principal
char sendBuffer[Config::DASHBOARD_JSON_SIZE];
constexpr size_t MAX_COMMAND_BYTES = 256;
}  // namespace

void ConnectivityManager::begin(CommandInbox &commands) {
  inbox = &commands;
  configured = strlen(WIFI_SSID) > 0;
  mqttEnabled = configured && MQTT_ENABLED && strlen(MQTT_HOST) > 0;

  // Rede própria do dashboard: funciona com ou sem roteador
  if (DASHBOARD_ENABLED) {
    WiFi.mode(configured ? WIFI_AP_STA : WIFI_AP);
    apActive = WiFi.softAP(DASHBOARD_AP_SSID, DASHBOARD_AP_PASSWORD);
    if (apActive) {
      Serial.printf("[WEB] Rede \"%s\" ativa. Dashboard: http://%s\n", DASHBOARD_AP_SSID,
                    WiFi.softAPIP().toString().c_str());
    } else {
      Serial.println("[WEB] Falha ao criar a rede do dashboard");
    }
  }

  if (!configured) {
    if (!apActive) WiFi.mode(WIFI_OFF);
    Serial.println("[WIFI] Sem credenciais: operando em MODO LOCAL");
    return;
  }

  const char *names[SLOT_COUNT] = {"telemetry", "status", "state", "street"};
  for (uint8_t i = 0; i < SLOT_COUNT; i++) {
    snprintf(outbox[i].topic, sizeof(outbox[i].topic), "public-lighting/%s/%s", DEVICE_ID, names[i]);
  }
  snprintf(topicAvailability, sizeof(topicAvailability), "public-lighting/%s/availability",
           DEVICE_ID);
  snprintf(topicCommand, sizeof(topicCommand), "public-lighting/%s/cmd", DEVICE_ID);

  if (mqttEnabled) {
    mqtt.setServer(MQTT_HOST, MQTT_PORT);
    mqtt.setBufferSize(Config::MQTT_BUFFER_SIZE);
    mqtt.setSocketTimeout(Config::MQTT_SOCKET_TIMEOUT_S);
    mqtt.setKeepAlive(30);
    mqtt.setCallback([this](char *topic, uint8_t *payload, unsigned int length) {
      onMessage(topic, payload, length);
    });
  } else {
    Serial.println("[MQTT] Desabilitado ou sem host configurado");
  }

  lock = xSemaphoreCreateMutex();

  if (!DASHBOARD_ENABLED) WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  // A senha nunca é impressa
  Serial.printf("[WIFI] Conectando a \"%s\"...\n", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  wifiStartMs = millis();
  lastWifiAttemptMs = wifiStartMs;

  xTaskCreatePinnedToCore(taskEntry, "net", TASK_STACK_BYTES, this, 1, nullptr, NETWORK_CORE);
}

void ConnectivityManager::taskEntry(void *arg) {
  static_cast<ConnectivityManager *>(arg)->taskLoop();
}

void ConnectivityManager::taskLoop() {
  for (;;) {
    uint32_t now = millis();
    handleWifi(now);
    if (mqttEnabled) handleMqtt(now);
    vTaskDelay(pdMS_TO_TICKS(TASK_PERIOD_MS));
  }
}

void ConnectivityManager::handleWifi(uint32_t now) {
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiUp) {
      wifiUp = true;
      Serial.printf("[WIFI] Conectado. IP: %s\n", WiFi.localIP().toString().c_str());
    }
    return;
  }

  if (wifiUp) {
    wifiUp = false;
    mqttUp = false;
    Serial.println("[WIFI] Conexao perdida. Controle local continua.");
  }

  if (now - lastWifiAttemptMs >= Config::WIFI_RETRY_INTERVAL_MS) {
    lastWifiAttemptMs = now;
    Serial.println("[WIFI] Nova tentativa de conexao");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

void ConnectivityManager::handleMqtt(uint32_t now) {
  if (!wifiUp) {
    mqttUp = false;
    return;
  }

  if (!mqtt.connected()) {
    if (mqttUp) {
      mqttUp = false;
      Serial.println("[MQTT] Conexao perdida");
    }
    if (lastMqttAttemptMs != 0 && now - lastMqttAttemptMs < Config::MQTT_RETRY_INTERVAL_MS) {
      return;
    }
    lastMqttAttemptMs = now | 1;

    const char *user = strlen(MQTT_USERNAME) > 0 ? MQTT_USERNAME : nullptr;
    const char *pass = strlen(MQTT_PASSWORD) > 0 ? MQTT_PASSWORD : nullptr;
    Serial.printf("[MQTT] Conectando a %s:%d...\n", MQTT_HOST, MQTT_PORT);
    if (mqtt.connect(DEVICE_ID, user, pass, topicAvailability, 1, true, "offline")) {
      mqtt.publish(topicAvailability, "online", true);
      // Sessão limpa a cada conexão: a assinatura precisa ser refeita sempre
      if (!mqtt.subscribe(topicCommand, 1)) {
        Serial.printf("[MQTT] Falha ao assinar %s\n", topicCommand);
      }
      mqttUp = true;
      Serial.println("[MQTT] Conectado");
    } else {
      Serial.printf("[MQTT] Falha (estado %d). Nova tentativa em %lus\n", mqtt.state(),
                    Config::MQTT_RETRY_INTERVAL_MS / 1000);
      return;
    }
  }

  mqtt.loop();
  flushPending();
}

void ConnectivityManager::flushPending() {
  for (uint8_t i = 0; i < SLOT_COUNT; i++) {
    Outbox &box = outbox[i];
    bool send = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (box.pending) {
      strlcpy(sendBuffer, box.buffer, sizeof(sendBuffer));
      box.pending = false;
      send = true;
    }
    xSemaphoreGive(lock);

    if (send && !mqtt.publish(box.topic, sendBuffer, box.retained)) {
      Serial.printf("[MQTT] Falha ao publicar em %s (%u bytes)\n", box.topic, strlen(sendBuffer));
    }
  }
}

void ConnectivityManager::queue(Slot slot, const char *json) {
  if (!mqttEnabled || !mqttUp) return;  // offline: descarta, sem acumular
  Outbox &box = outbox[slot];
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(box.buffer, json, box.size);
  box.pending = true;
  xSemaphoreGive(lock);
}

void ConnectivityManager::publishTelemetry(const char *json) { queue(TELEMETRY, json); }
void ConnectivityManager::publishStatus(const char *json) { queue(STATUS, json); }
void ConnectivityManager::publishState(const char *json) { queue(STATE, json); }
void ConnectivityManager::publishStreet(const char *json) { queue(STREET, json); }

// Comando do hub. Roda dentro de mqtt.loop(), na tarefa de rede. Formatos aceitos:
//   {"type":"lamp","z":1..4,"mode":"auto|off|on","pct":1..100}   (pct opcional)
//   {"type":"lamps_check"}
//   {"type":"test","c":"CODIGO"}  /  {"type":"confirm","c":"CODIGO"}
//   {"type":"time","ms":EPOCH_MS,"tz":MINUTOS}
//   {"type":"street_reset"}
// A validação é a da CommandInbox: o hub não pode pedir nada que o painel local não possa.
void ConnectivityManager::onMessage(char *topic, uint8_t *payload, unsigned int length) {
  if (strcmp(topic, topicCommand) != 0) return;
  if (length > MAX_COMMAND_BYTES) {
    Serial.printf("[MQTT] Comando ignorado: %u bytes\n", length);
    return;
  }

  JsonDocument doc;
  if (deserializeJson(doc, payload, length)) {
    Serial.println("[MQTT] Comando ignorado: JSON invalido");
    return;
  }

  const char *type = doc["type"] | "";
  CommandInbox::Result result = CommandInbox::Result::INVALID;
  if (strcmp(type, "lamp") == 0) {
    long pct = !doc["pct"].isNull() ? doc["pct"].as<long>() : CommandInbox::DEFAULT_PERCENT;
    result = inbox->lamp(doc["z"] | 0L, doc["mode"] | "", pct);
  } else if (strcmp(type, "lamps_check") == 0) {
    inbox->lampCheck();
    result = CommandInbox::Result::OK;
  } else if (strcmp(type, "test") == 0) {
    result = inbox->request(CommandInbox::RequestType::TEST, doc["c"] | "");
  } else if (strcmp(type, "confirm") == 0) {
    result = inbox->request(CommandInbox::RequestType::CONFIRM, doc["c"] | "");
  } else if (strcmp(type, "time") == 0) {
    // Epoch em ms passa de 32 bits; double representa inteiros exatos até 2^53
    result = inbox->clock(static_cast<int64_t>(doc["ms"] | 0.0), doc["tz"] | 0L);
  } else if (strcmp(type, "street_reset") == 0) {
    inbox->streetReset();
    result = CommandInbox::Result::OK;
  }

  Serial.printf("[MQTT] Comando do hub \"%s\": %s\n", type, CommandInbox::resultMessage(result));
}
