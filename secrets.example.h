#pragma once

// Copie este arquivo para include/secrets.h e preencha com seus dados.
// include/secrets.h está no .gitignore: nunca versione senhas.

// Redes Wi-Fi: o poste entra na que estiver ao alcance. Sem nenhuma, opera só em modo local.
#define WIFI_NETWORKS {{"uaifai-brum", "SENHA-DA-REDE"}, {"uaifai-tiradenes", "SENHA-DA-REDE"}}

// Broker MQTT na nuvem (HiveMQ Cloud): endereço do cluster, sem "mqtts://" nem porta
#define MQTT_ENABLED true
#define MQTT_HOST "SEU-CLUSTER.s1.eu.hivemq.cloud"
#define MQTT_PORT 8883
#define MQTT_USERNAME "credencial-do-poste"
#define MQTT_PASSWORD "senha-da-credencial"

// Opcional: sem DEVICE_ID, o nome é "poste-" + final do MAC (cada ESP32 aparece sozinho no hub)
// #define DEVICE_ID "poste-01"

// Dashboard web: o ESP32 cria esta rede; acesse http://192.168.4.1
#define DASHBOARD_ENABLED true
#define DASHBOARD_AP_SSID "Iluminacao-IoT"
#define DASHBOARD_AP_PASSWORD "troque-esta-senha"
