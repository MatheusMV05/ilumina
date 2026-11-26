#pragma once

#include <Arduino.h>
#include <WebServer.h>

#include "AppConfig.h"
#include "CommandInbox.h"

// Dashboard web servido pelo próprio ESP32.
//   GET  /                     página do painel (HTML/JS embutidos, sem internet)
//   GET  /api/state            estado completo em JSON
//   POST /api/test?c=CODIGO    inicia o teste prático de um sensor (só observa)
//   POST /api/confirm?c=CODIGO usuário confirma que viu os LEDs acenderem
//   GET  /api/street           estatísticas da rua por hora do dia
//   POST /api/time?ms=&tz=     painel informa a hora (epoch em ms) e o fuso (minutos)
//   POST /api/street/reset     zera as estatísticas da rua
//   POST /api/lamp?z=1..4&mode=auto|off|on&pct=N  comando de uma luminária
//   POST /api/lamps/check      verifica se cada LED está no circuito (pisca um por vez)
// Roda numa tarefa própria no núcleo 0: requisições lentas não afetam a iluminação.
// /api/lamp é a única rota que aciona saídas; o firmware volta tudo para AUTO ao reiniciar.
// Os pedidos vão para a CommandInbox, a mesma usada pelos comandos que chegam do hub por MQTT.
class DashboardServer {
 public:
  void begin(CommandInbox &inbox);
  // Chamado pelo loop principal com o JSON mais recente
  void setState(const char *json);
  void setStreet(const char *json);

 private:
  static void taskEntry(void *arg);
  void handleRoot();
  void handleState();
  void handleRequest(CommandInbox::RequestType type);
  void reply(CommandInbox::Result result);
  void handleStreet();
  void handleTime();
  void handleStreetReset();
  void handleLamp();
  void handleLampCheck();

  WebServer server{Config::DASHBOARD_PORT};
  SemaphoreHandle_t lock = nullptr;
  bool running = false;

  CommandInbox *inbox = nullptr;

  char state[Config::DASHBOARD_JSON_SIZE] = "{}";
  char street[Config::STREET_JSON_SIZE] = "{}";
};
