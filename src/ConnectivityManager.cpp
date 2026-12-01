#include "ConnectivityManager.h"

#include <ArduinoJson.h>
#include <esp_system.h>
#include <time.h>

#include "Certificates.h"
#include "HubProtocol.h"

namespace {
constexpr uint32_t TASK_STACK_BYTES = 6144;
constexpr uint32_t TASK_PERIOD_MS = 50;
constexpr BaseType_t NETWORK_CORE = 0;  // o loop do Arduino roda no núcleo 1

// Cópia da mensagem fora do lock: publicar pode demorar e não pode segurar o loop principal
char sendBuffer[Config::STATE_JSON_SIZE];
constexpr size_t MAX_COMMAND_BYTES = 256;

const WifiNetwork NETWORKS[] = WIFI_NETWORKS;
}  // namespace

bool ConnectivityManager::clockSynced() const {
  return static_cast<int64_t>(time(nullptr)) > Config::CLOCK_VALID_AFTER_S;
}

void ConnectivityManager::begin(CommandInbox &commands) {
  inbox = &commands;

  if (strlen(DEVICE_ID) > 0) {
    strlcpy(id, DEVICE_ID, sizeof(id));
  } else {
    uint8_t mac[6];
    esp_efuse_mac_get_default(mac);
    HubProtocol::formatDeviceId(mac, id, sizeof(id));
  }
  Serial.printf("[REDE] Nome deste poste: %s\n", id);

  uint8_t networks = 0;
  for (const WifiNetwork &n : NETWORKS) {
    if (n.ssid && strlen(n.ssid) > 0) {
      wifiMulti.addAP(n.ssid, n.password);
      networks++;
    }
  }
  if (strlen(WIFI_SSID) > 0) {
    wifiMulti.addAP(WIFI_SSID, WIFI_PASSWORD);
    networks++;
  }
  configured = networks > 0;
  mqttEnabled = configured && MQTT_ENABLED && strlen(MQTT_HOST) > 0;

  WiFi.mode(configured ? WIFI_STA : WIFI_OFF);

  if (!configured) {
    Serial.println("[WIFI] Sem credenciais: operando em MODO LOCAL");
    return;
  }

  const char *names[SLOT_COUNT] = {"telemetry", "status", "state", "street"};
  for (uint8_t i = 0; i < SLOT_COUNT; i++) {
    snprintf(outbox[i].topic, sizeof(outbox[i].topic), "public-lighting/%s/%s", id, names[i]);
  }
  snprintf(topicAvailability, sizeof(topicAvailability), "public-lighting/%s/availability", id);
  snprintf(topicCommand, sizeof(topicCommand), "public-lighting/%s/cmd", id);

  if (mqttEnabled) {
    wifiClient.setCACert(BROKER_ROOT_CA_PEM);
    wifiClient.setHandshakeTimeout(Config::TLS_HANDSHAKE_TIMEOUT_S);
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

  // A primeira tentativa acontece já na tarefa de rede, sem atrasar o boot
  Serial.printf("[WIFI] Procurando %u rede(s) conhecida(s)...\n", networks);
  wifiStartMs = millis();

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
      strlcpy(ssid, WiFi.SSID().c_str(), sizeof(ssid));
      wifiUpSinceMs = now;
      wifiUp = true;
      Serial.printf("[WIFI] Conectado a \"%s\". IP: %s\n", ssid, WiFi.localIP().toString().c_str());
      if (!ntpStarted) {
        // O SNTP segue acertando a hora sozinho depois disso
        configTime(Config::NTP_GMT_OFFSET_S, 0, Config::NTP_SERVER_1, Config::NTP_SERVER_2);
        ntpStarted = true;
      }
    }
    return;
  }

  if (wifiUp) {
    wifiUp = false;
    mqttUp = false;
    ssid[0] = '\0';
    Serial.println("[WIFI] Conexao perdida. Controle local continua.");
  }

  if (lastWifiAttemptMs == 0 || now - lastWifiAttemptMs >= Config::WIFI_RETRY_INTERVAL_MS) {
    lastWifiAttemptMs = now | 1;
    // Varre as redes e conecta na conhecida de sinal mais forte (bloqueia alguns segundos,
    // só nesta tarefa). A senha nunca é impressa.
    if (wifiMulti.run(Config::WIFI_CONNECT_TIMEOUT_MS) != WL_CONNECTED) {
      // O WiFiMulti insiste sempre na de sinal mais forte, mesmo que ela recuse a conexão:
      // a cada falha, tenta também uma rede da lista, em rodízio
      constexpr uint8_t COUNT = sizeof(NETWORKS) / sizeof(NETWORKS[0]);
      const WifiNetwork &fallback = NETWORKS[fallbackNetwork];
      fallbackNetwork = HubProtocol::nextNetwork(fallbackNetwork, COUNT);
      if (fallback.ssid && strlen(fallback.ssid) > 0) {
        Serial.printf("[WIFI] Tentando \"%s\"\n", fallback.ssid);
        WiFi.disconnect();
        WiFi.begin(fallback.ssid, fallback.password);
        WiFi.waitForConnectResult(Config::WIFI_CONNECT_TIMEOUT_MS);
      }
    }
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
    if (!HubProtocol::mayConnect(clockSynced(), wifiUpSinceMs, now)) {
      if (lastNtpLogMs == 0 || now - lastNtpLogMs >= Config::NTP_WAIT_LOG_MS) {
        lastNtpLogMs = now | 1;
        Serial.println("[NTP] Aguardando hora certa para conectar ao broker");
      }
      return;
    }
    lastMqttAttemptMs = now | 1;

    const char *user = strlen(MQTT_USERNAME) > 0 ? MQTT_USERNAME : nullptr;
    const char *pass = strlen(MQTT_PASSWORD) > 0 ? MQTT_PASSWORD : nullptr;
    Serial.printf("[MQTT] Conectando a %s:%d...\n", MQTT_HOST, MQTT_PORT);
    if (mqtt.connect(id, user, pass, topicAvailability, 1, true, "offline")) {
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
  // Painel do hub aberto: não aciona nada, só acelera a publicação (sem log, chega a cada 10 s)
  if (strcmp(type, "watch") == 0) {
    if (watchCallback) watchCallback(millis());
    return;
  }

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
