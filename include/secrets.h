#pragma once

// Configuração do projeto acadêmico, versionada por decisão do grupo. O repositório é público.

#define WIFI_NETWORKS {{"uaifai-brum", "bemvindoaocesar"}, {"uaifai-tiradentes", "bemvindoaocesar"}}

// Credencial do poste no EMQX Cloud: cadastrar a mesma em Access Control > Authentication
#define MQTT_ENABLED true
#define MQTT_HOST "z00cfb6f.ala.us-east-1.emqxsl.com"
#define MQTT_PORT 8883
#define MQTT_USERNAME "poste"
#define MQTT_PASSWORD "c31abe8c7f887ac0f3a746290ffc55c6"
