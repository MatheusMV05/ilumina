// Gestão Inteligente de Iluminação Pública com IoT — firmware principal.
// Este arquivo só coordena os módulos; a lógica fica em cada um deles.

#include <Arduino.h>
#include <time.h>

#include "AppConfig.h"
#include "Calibration.h"
#include "CommandInbox.h"
#include "ConnectivityManager.h"
#include "Diagnostics.h"
#include "HubProtocol.h"
#include "LampMonitor.h"
#include "DisplayManager.h"
#include "LightingController.h"
#include "SensorManager.h"
#include "SensorValidator.h"
#include "StreetStats.h"
#include "Telemetry.h"

namespace {

SensorManager sensors;
LightingController lighting;
DisplayManager display;
Diagnostics diagnostics;
ConnectivityManager network;
SensorValidator validator;
Calibration calibration;
StreetStats street;
LampMonitor lamps;
CommandInbox inbox;

char jsonBuffer[Config::STATE_JSON_SIZE];
char streetBuffer[Config::STREET_JSON_SIZE];

uint32_t lastSerialLogMs = 0;
uint32_t lastTelemetryMs = 0;
uint32_t lastStatusMs = 0;
uint32_t lastStreetJsonMs = 0;
uint32_t lastHubStateMs = 0;
// Último {"type":"watch"} do painel do hub; escrito pela tarefa de rede
volatile uint32_t lastWatchMs = 0;
volatile bool everWatched = false;
bool wasWatched = false;
bool mqttWasConnected = false;
bool streetClockSet = false;

bool due(uint32_t &last, uint32_t interval, uint32_t now) {
  if (last != 0 && now - last < interval) return false;
  last = now | 1;
  return true;
}

void logState(const AppSnapshot &s) {
  const SensorReadings &r = s.readings;
  Serial.printf(
      "[LOOP] LDR amb=%d%s usado=%d local=%d | dist=%s%.0fcm fundo=%.0fcm mov=%s IR=%s | %s %u%% (%s) | "
      "T=%.1f U=%.0f MQ=%d SOM=%.0f\n",
      r.ambientAdc.value, r.ambientAdc.valid ? "" : "(!)", s.ambientUsed, r.localAdc.value,
      r.distanceCm.valid ? "" : "sem eco/", r.distanceCm.value, r.motionBackgroundCm,
      r.ultrasonicPresence ? "SIM" : "nao", r.irDetected.value ? "SIM" : "nao",
      s.readings.ambientAdc.valid ? (s.lighting.isNight() ? "NOITE" : "DIA") : "N/D",
      s.lighting.zonePercent(0), LightingController::modeTelemetryLabel(s.lighting.mode()),
      r.temperatureC.value, r.humidity.value, r.mq135Adc.value, r.noiseRms.value);
}

}  // namespace

void setup() {
  Serial.begin(Config::SERIAL_BAUD);
  delay(300);
  Serial.println("\n=== ILUMINACAO IOT ===");

  sensors.begin();
  lighting.begin();

  uint8_t oledAddress = 0;
  bool oledFound = display.begin(oledAddress);
  display.showBoot();
  delay(Config::BOOT_SCREEN_MS);

  // A rede começa a conectar em segundo plano durante os testes
  inbox.begin();
  network.begin(inbox);
  street.begin();
  network.onWatch([](uint32_t ms) {
    lastWatchMs = ms;
    everWatched = true;
  });

  diagnostics.attachLamps(lamps);
  diagnostics.runBootSequence(sensors, lighting, display, network, validator, oledFound,
                              oledAddress);
  // Verifica cada LED no fim do boot: um LED ausente já aparece como pendência
  lamps.check(lighting, sensors.readings().ambientLink.state == Link::CONNECTED, millis());
}

void loop() {
  uint32_t now = millis();

  sensors.update(now);
  const SensorReadings &r = sensors.readings();

  // Pedidos do painel local (HTTP) ou do hub (MQTT): testes práticos e confirmações visuais
  Component requested;
  switch (inbox.takeRequest(requested)) {
    case CommandInbox::RequestType::TEST: validator.start(requested, r, now); break;
    case CommandInbox::RequestType::CONFIRM: validator.confirm(requested, now); break;
    default: break;
  }
  // Comandos de luminária e verificação dos LEDs
  CommandInbox::LampCommand lampCommands[Pins::LAMP_COUNT];
  inbox.takeLampCommands(lampCommands, Pins::LAMP_COUNT);
  for (uint8_t zone = 0; zone < Pins::LAMP_COUNT; zone++) {
    if (!lampCommands[zone].pending) continue;
    lighting.setZoneControl(zone, static_cast<ZoneControl>(lampCommands[zone].control), lampCommands[zone].percent);
    Serial.printf("[LEDS] comando: L%u -> %s %u%%\n", zone + 1,
                  LightingController::controlLabel(lighting.zoneControl(zone)), lighting.manualPercent(zone));
  }
  // Verificação pedida pelo painel ou periódica: um LED retirado com o poste ligado aparece
  // sem ninguém clicar. A periódica espera o fim de um teste prático, que lê os LDRs
  bool lampCheckRequested = inbox.takeLampCheck();
  bool lampCheckDue = Config::LAMP_AUTO_CHECK_MS != 0 && !validator.busy() &&
                      now - lamps.lastCheckMs() >= Config::LAMP_AUTO_CHECK_MS;
  if (lampCheckRequested || lampCheckDue) {
    lamps.check(lighting, r.ambientLink.state == Link::CONNECTED, now);
  }
  validator.update(r, now);
  diagnostics.evaluate(r, network, validator, now);

  // Presença = HC-SR04 OU IR. Um sensor em falha confirmada não dispara presença.
  // O som (KY-038) não conta como presença: só é medido e exibido.
  bool presenceHc = r.ultrasonicPresence &&
                    diagnostics.health(Component::ULTRASONIC) != Health::FAILURE;
  bool presenceIr = r.irDetected.value;

  // Leitura que decide dia/noite: filtrada e sem o desvio que os próprios LEDs causam no LDR
  float lampLevel = 0;
  for (uint8_t zone = 0; zone < Pins::LAMP_COUNT; zone++) lampLevel += lighting.zonePercent(zone);
  lampLevel /= Pins::LAMP_COUNT * 100.0f;
  int ambientUsed = static_cast<int>(r.ambientFiltered - diagnostics.lampCrosstalk() * lampLevel + 0.5f);

  LightingInputs inputs;
  inputs.ambientValid = r.ambientAdc.valid && r.ambientFiltered >= 0;
  inputs.ambientAdc = ambientUsed;
  inputs.presenceDetected = presenceHc || presenceIr;
  inputs.presenceAvailable = diagnostics.presenceAvailable();
  lighting.update(inputs, now);

  // Estatísticas da rua: o som nunca conta como presença, só como nível de barulho
  int64_t clockMs;
  int16_t tzMinutes;
  if (inbox.takeClock(clockMs, tzMinutes)) street.setClock(clockMs, tzMinutes);
  // Com internet, a hora vem do NTP: as estatísticas da rua não dependem mais do painel
  if (!streetClockSet && network.clockSynced()) {
    street.setClock(static_cast<int64_t>(time(nullptr)) * 1000, Config::NTP_GMT_OFFSET_S / 60);
    streetClockSet = true;
    Serial.println("[NTP] Hora acertada");
  }
  if (inbox.takeStreetReset()) street.reset();
  street.update(r, inputs.presenceDetected, now);

  bool mq135WarmingUp = now < Config::MQ135_WARMUP_MS;
  display.update(now, r, lighting, diagnostics, network, mq135WarmingUp);

  AppSnapshot snapshot{r,   lighting,       diagnostics, network,    validator, lamps,
                       now, mq135WarmingUp, presenceHc,  presenceIr, ambientUsed};

  if (due(lastSerialLogMs, Config::SERIAL_LOG_INTERVAL_MS, now)) {
    logState(snapshot);
  }

  // Depuração pelo Serial Monitor: "j" imprime o JSON do dashboard; "h" lista os comandos de calibração
  while (Serial.available()) {
    char command = Serial.read();
    if (calibration.handle(command, sensors, lighting)) continue;
    if (command == 'j') {
      size_t length = buildDashboardJson(snapshot, jsonBuffer, sizeof(jsonBuffer));
      Serial.printf("[JSON %u/%u bytes] %s\n", length, sizeof(jsonBuffer), jsonBuffer);
    }
  }
  calibration.update(now, sensors, lighting);

  if (network.mqttConfigured()) {
    // Status sai logo após (re)conectar e depois periodicamente
    bool mqttUp = network.mqttConnected();
    if ((mqttUp && !mqttWasConnected) || due(lastStatusMs, Config::STATUS_INTERVAL_MS, now)) {
      lastStatusMs = now | 1;
      buildStatusJson(snapshot, jsonBuffer, sizeof(jsonBuffer));
      network.publishStatus(jsonBuffer);
    }
    bool justConnected = mqttUp && !mqttWasConnected;
    mqttWasConnected = mqttUp;

    if (due(lastTelemetryMs, Config::TELEMETRY_INTERVAL_MS, now)) {
      buildTelemetryJson(snapshot, jsonBuffer, sizeof(jsonBuffer));
      network.publishTelemetry(jsonBuffer);
    }

    // Estado completo e estatísticas para o painel do hub: rápido só com alguém assistindo.
    // millis() novo: o watch pode ter chegado depois do "now" deste ciclo.
    bool watched = HubProtocol::isWatched(lastWatchMs, everWatched, millis());
    bool startedWatching = watched && !wasWatched;
    wasWatched = watched;
    if (startedWatching || justConnected || due(lastHubStateMs, HubProtocol::stateIntervalMs(watched), now)) {
      lastHubStateMs = now | 1;
      buildDashboardJson(snapshot, jsonBuffer, sizeof(jsonBuffer));
      network.publishState(jsonBuffer);
    }
    if (startedWatching || justConnected || due(lastStreetJsonMs, HubProtocol::streetIntervalMs(watched), now)) {
      lastStreetJsonMs = now | 1;
      street.buildJson(streetBuffer, sizeof(streetBuffer));
      network.publishStreet(streetBuffer);
    }
  }
}
