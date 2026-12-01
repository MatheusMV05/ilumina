<div align="center">

<img src=".github/assets/ilumina-frutiger-aero.svg" alt="Ilumina: banner Frutiger Aero com céu azul, paisagem verde e poste de iluminação conectado" width="100%">

<br>

**Uma cidade mais inteligente começa pela luz.**

Um protótipo de iluminação pública adaptativa com **ESP32, sensores, diagnóstico integrado e monitoramento em tempo real**.

[![ESP32](https://img.shields.io/badge/ESP32-IoT-178AB2?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-Firmware-30A3C4?style=for-the-badge&logo=platformio&logoColor=white)](https://platformio.org/)
[![Arduino](https://img.shields.io/badge/Arduino-C%2B%2B-17AC9C?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
![Status](https://img.shields.io/badge/status-protótipo_acadêmico-76CD8B?style=for-the-badge)

[Visão geral](#-visão-geral) · [Funcionamento](#-como-funciona) · [Instalação](#-começando) · [Hub](#-hub-na-nuvem) · [Hardware](#-hardware-e-pinagem) · [Documentação](#-documentação)

</div>

---

## 🌿 Visão geral

O **Ilumina** é um projeto acadêmico de **gestão inteligente da iluminação pública com IoT**. Em vez de manter as luminárias na potência máxima o tempo todo, o sistema adapta sua intensidade à luminosidade ambiente e à presença de pessoas ou objetos.

Um **ESP32** lê os sensores, controla **quatro LEDs que simulam postes**, mostra informações no **display OLED SSD1306** e se conecta sozinho, por **MQTT com TLS**, a um **hub na nuvem** (Vercel + EMQX Cloud), onde cada poste conectado aparece com seu painel e pode ser gerenciado a distância.

> [!IMPORTANT]
> **A iluminação funciona sem internet.** Wi-Fi e MQTT não são necessários para a lógica de controle: mesmo sem conexão com o roteador, o ESP32 continua operando os LEDs localmente.

### O que torna o Ilumina interessante?

- **Iluminação adaptativa** com PWM, transições suaves e histerese de luminosidade.
- **Monitoramento de sensores** com status de conexão, leituras e testes práticos.
- **Diagnóstico de inicialização** no OLED e no monitor serial.
- **Operação degradada segura** quando o LDR ou a detecção de presença não estão disponíveis.
- **Conexão automática** a uma das redes Wi-Fi conhecidas e ao broker na nuvem.
- **Hub na nuvem** com a lista de postes e o painel de cada um, sem bloquear o controle local.

## ✨ Funcionalidades

| Recurso | O que faz |
| :--- | :--- |
| 💡 Iluminação inteligente | Ajusta os quatro LEDs de acordo com dia, noite e presença |
| 🌤️ LDR ambiente | Identifica transições de luminosidade com histerese |
| 🚶 HC-SR04 | Detecta presença na faixa configurada |
| 🌡️ DHT11 | Monitora temperatura e umidade |
| 🎙️ KY-038 | Acompanha variações relativas no nível sonoro, sem gravar áudio |
| 🧪 Testes de hardware | Diagnósticos no boot e testes sob demanda pelo painel |
| 📺 OLED SSD1306 | Exibe condições e estados do sistema localmente |
| 🫧 Hub na nuvem | Lista os postes e mostra leituras, alertas, históricos e decisões de cada um |
| 📡 MQTT com TLS | Publica estado e telemetria e recebe comandos do hub |

## ⚡ Como funciona

O firmware considera a luminosidade ambiente e, durante a noite, a presença nas proximidades das luminárias.

| Condição | Intensidade |
| :--- | ---: |
| ☀️ Dia | **0%** |
| 🌙 Noite sem presença | **25%** |
| 🚶 Noite com presença | **100%** |
| ⚠️ LDR ambiente indisponível | **100% — modo seguro** |
| ⚠️ Noite sem sensor de presença confirmado | **100% — modo seguro** |

Após a última presença, a intensidade elevada é mantida por **10 segundos**. Os limiares e tempos podem ser calibrados em [`include/AppConfig.h`](include/AppConfig.h).

```mermaid
flowchart TD
    A["Ler sensores"] --> B{"Leitura do LDR válida?"}
    B -- Não --> S["Modo seguro: 100%"]
    B -- Sim --> C{"É dia?"}
    C -- Sim --> D["Luminárias: 0%"]
    C -- Não --> E{"Presença disponível?"}
    E -- Não --> S
    E -- Sim --> F{"Presença detectada?"}
    F -- Sim --> G["Luminárias: 100%"]
    F -- Não --> H["Luminárias: 25%"]
    D --> I["Atualizar OLED e publicar no hub"]
    S --> I
    G --> I
    H --> I
```

### Arquitetura

```mermaid
flowchart LR
    subgraph INPUT["Entradas"]
      L["LDRs"]
      U["HC-SR04"]
      T["DHT11"]
      A["KY-038"]
    end
    subgraph ESP["ESP32 · Arduino / C++"]
      S["SensorManager"]
      V["SensorValidator / Diagnostics"]
      C["LightingController"]
      S --> V
      S --> C
    end
    subgraph OUTPUT["Saídas"]
      LEDs["4 LEDs PWM"]
      OLED["OLED SSD1306"]
      MQTT["MQTT/TLS"]
    end
    L --> S
    U --> S
    T --> S
    A --> S
    C --> LEDs
    V --> OLED
    V --> MQTT
    MQTT <--> BROKER["EMQX Cloud"]
    BROKER <--> HUB["Hub na Vercel"]
```

## 🚀 Começando

### Requisitos

- Placa **ESP32 DevKit / NodeMCU-32S com ESP-WROOM-32**, 38 pinos, conforme o protótipo.
- Cabo USB de dados e computador com [PlatformIO](https://platformio.org/) instalado (CLI ou extensão do VS Code).
- Componentes da [tabela de hardware](#-hardware-e-pinagem), conforme a montagem desejada.

### 1. Clone o repositório

```bash
git clone https://github.com/MatheusMV05/ilumina.git
cd ilumina
```

### 2. Configure as credenciais

O firmware compila e controla a iluminação mesmo sem `include/secrets.h`. Para o poste aparecer no hub, copie o modelo:

```bash
cp secrets.example.h include/secrets.h
```

Edite `include/secrets.h`:

```cpp
// O poste entra na primeira rede conhecida que estiver ao alcance
#define WIFI_NETWORKS {{"uaifai-brum", "SENHA"}, {"uaifai-tiradenes", "SENHA"}}

// Credencial do poste no EMQX Cloud
#define MQTT_HOST "SEU-ENDERECO.emqxsl.com"
#define MQTT_PORT 8883
#define MQTT_USERNAME "credencial-do-poste"
#define MQTT_PASSWORD "senha-da-credencial"

// Opcional: sem isso, o nome é "poste-" + final do MAC
// #define DEVICE_ID "poste-01"
```

> [!CAUTION]
> `include/secrets.h` é versionado por decisão do grupo, e o repositório é público: tudo o que for commitado nele fica visível para qualquer pessoa.

### 3. Compile e envie ao ESP32

```bash
pio run
pio run -t upload
pio device monitor
```

O monitor serial usa **115200 baud**. O arquivo [`platformio.ini`](platformio.ini) contém portas de upload/monitor configuradas com um padrão macOS (`/dev/cu.usbserial-*`); em Windows ou Linux, ajuste esses valores para a porta detectada ou remova-os para seleção automática.

As dependências, incluindo **Adafruit SSD1306**, **Adafruit GFX**, **DHT sensor library**, **Adafruit Unified Sensor** e **PubSubClient**, são gerenciadas pelo PlatformIO.

## 🫧 Hub na nuvem

O painel não roda mais no ESP32. Ele fica no **hub**, publicado na Vercel a partir da branch [`feat/hub-central`](../../tree/feat/hub-central) (pasta `hub/`), e conversa com os postes pelo broker **EMQX Cloud**.

```text
ESP32 (poste) ── MQTT/TLS 8883 ──► EMQX Cloud ◄── MQTT/WSS 8084 ── navegador (hub na Vercel)
```

Ao ligar, o poste:

1. entra em `uaifai-brum` ou `uaifai-tiradenes`, a que estiver ao alcance;
2. acerta o relógio por NTP (o MQTT espera até 60 s pela hora certa e depois conecta assim mesmo; este core valida a cadeia do certificado, não as datas);
3. conecta ao EMQX Cloud e passa a aparecer no hub como conectado.

Sem internet, a iluminação segue funcionando e o OLED segue mostrando o estado; só o hub fica sem dados.

O painel está em `hub/` e funciona com dados simulados: `cd hub && npm install && npm run dev`, depois abra `http://localhost:5173/?demo`.

## 🔌 Hardware e pinagem

O protótipo utiliza uma placa **ESP32 de 38 pinos**. Confira os nomes impressos nos terminais da placa: a disposição dos pinos varia entre modelos.

| Componente | Conexões no ESP32 | Observação |
| :--- | :--- | :--- |
| OLED SSD1306 | SDA: **GPIO 21** · SCL: **GPIO 22** | I²C, 3,3 V |
| HC-SR04 | TRIG: **GPIO 5** · ECHO: **GPIO 18** | Alimentação 5 V; ECHO exige divisor resistivo |
| DHT11 | DATA: **GPIO 4** | Alimentação 3,3 V |
| KY-038 | AO: **GPIO 34** · DO: **GPIO 35** | Alimentação 3,3 V; GPIOs só de entrada |
| LDR ambiente | **GPIO 33** | Divisor com resistor de 10 kΩ |
| LDR do poste | **GPIO 32** | Divisor com resistor de 10 kΩ; monitora o LED 1 |
| Quatro LEDs | **GPIO 25, 26, 27, 13** | Um resistor de 220 Ω por LED |
| LED de status | **GPIO 19** | Resistor de 220 Ω |

**Sensores opcionais não instalados na montagem atual:** IR e MQ-135. Estão desabilitados por padrão em `AppConfig.h` e exigem conexão e configuração antes de serem habilitados.

<div align="center">
<img src="esquema-ligacao.svg" alt="Esquema de ligação elétrica do protótipo Ilumina" width="86%">
<br>
<sub>Esquema de ligação do hardware.</sub>
</div>

### Segurança elétrica

> [!WARNING]
> - **Nunca conecte o ECHO de 5 V do HC-SR04 diretamente ao ESP32.** Use o divisor de tensão de **1 kΩ + 2 kΩ** descrito na documentação.
> - Compartilhe o **GND** entre todos os componentes.
> - Não aplique 5 V externos ao pino **3V3**.
> - Os LEDs representam luminárias em uma **maquete**. O projeto não implementa acionamento direto de rede elétrica ou de postes reais.

Detalhes de montagem e diagnósticos estão em [`gestao_inteligente_iluminacao_publica_iot.md`](gestao_inteligente_iluminacao_publica_iot.md), [`include/PinMap.h`](include/PinMap.h) e [`chat-esquema-esp32.md`](chat-esquema-esp32.md).

## 📡 Tópicos MQTT

Prefixo `public-lighting/{DEVICE_ID}/`:

| Tópico | Sentido | Conteúdo | Ritmo |
| :--- | :--- | :--- | :--- |
| `availability` | poste → hub | `online` / `offline` (testamento), retido | na conexão e na queda |
| `status` | poste → hub | saúde dos componentes, retido | 60 s |
| `telemetry` | poste → hub | resumo das leituras | 15 s |
| `state` | poste → hub | estado completo do painel, retido | **1 s com o painel aberto, 5 min sem** |
| `street` | poste → hub | estatísticas da rua, retido | **5 s com o painel aberto, 10 min sem** |
| `cmd` | hub → poste | comandos JSON (`lamp`, `lamps_check`, `test`, `confirm`, `street_reset`, `watch`) | sob demanda |

O painel aberto envia `{"type":"watch"}` a cada 10 s. O poste só publica rápido até 30 s depois do último, o que mantém o uso dentro da franquia gratuita do EMQX (1 GB/mês). Os comandos são validados no poste (`src/CommandInbox.cpp`) antes de chegar à iluminação.

A conectividade roda numa tarefa própria: quedas de Wi-Fi ou do broker não impedem o controle local da iluminação.

## 🩺 Diagnóstico e validação

Ao ligar, o firmware executa uma sequência de verificações e exibe estados no OLED e no serial. Os testes incluem:

- Verificação visual dos LEDs e análise do LDR próximo ao primeiro poste.
- Leitura e plausibilidade dos LDRs, DHT11 e KY-038.
- Resposta do sensor ultrassônico com solicitação de aproximação de objeto.
- Identificação do OLED pela conexão I²C.
- Estado da conectividade Wi-Fi/MQTT.

Os testes práticos solicitados ao operador têm tempo limite e não devem travar a inicialização.

**Roteiro recomendado:** simule dia e noite cobrindo/iluminando o LDR; aproxime um objeto do HC-SR04 durante a noite; desconecte um sensor e observe o modo seguro; desligue o Wi-Fi para confirmar a autonomia local.

## 📁 Estrutura do projeto

```text
ilumina/
├── .github/
│   └── assets/
│       └── ilumina-frutiger-aero.svg
├── include/
│   ├── AppConfig.h           # Parâmetros e calibração
│   ├── PinMap.h              # GPIOs dos componentes
│   ├── SensorManager.h       # Leituras
│   ├── SensorValidator.h     # Validação e testes
│   ├── Diagnostics.h         # Saúde dos componentes
│   ├── LightingController.h  # Controle adaptativo
│   ├── DisplayManager.h      # Interface OLED
│   ├── ConnectivityManager.h # Wi-Fi, NTP e MQTT/TLS
│   ├── CommandInbox.h        # Comandos que chegam do hub
│   ├── Certificates.h        # Certificado raiz do broker (público)
│   └── Telemetry.h           # Estados em JSON
├── src/                      # Implementações C++ e main.cpp
├── lib/HubProtocol/          # Regras do protocolo com o hub (testadas no PC)
├── hub/                      # Painel web (React + TypeScript)
│   ├── src/                  # Componentes, tipos e simulação
├── web-prototipo/            # Mesmo painel, só com dados simulados
├── test/                     # pio test -e native
├── platformio.ini
├── secrets.example.h
├── esquema-ligacao.svg
└── gestao_inteligente_iluminacao_publica_iot.md
```

## 📚 Documentação

| Arquivo | Conteúdo |
| :--- | :--- |
| [Documentação técnica completa](gestao_inteligente_iluminacao_publica_iot.md) | Planejamento, montagem e especificações do protótipo |
| [Mapa de pinos](include/PinMap.h) | GPIOs efetivamente usados no firmware |
| [Configuração](include/AppConfig.h) | Limiares, tempos, opções e parâmetros |
| [Esquema elétrico](esquema-ligacao.svg) | Diagrama da ligação |
| [Painel web](hub/src/App.tsx) | Código-fonte do dashboard |
| [Protótipo](web-prototipo/) | Painel com dados simulados, sem ESP32 |
| [Credenciais de exemplo](secrets.example.h) | Modelo de configuração local |

## 🌍 Impacto e limitações

O projeto está alinhado com o debate sobre **energia limpa, cidades sustentáveis e eficiência de recursos** (ODS 7, 11 e 13). A proposta acadêmica estabelece metas de redução de consumo e melhoria na manutenção, **mas esses resultados ainda não são métricas comprovadas pelo protótipo**.

A demonstração utiliza LEDs de baixa potência, não luminárias públicas reais. Os LDRs produzem valores ADC, e o KY-038 mede níveis **relativos** de som, não decibéis SPL calibrados. A verificação de alguns LEDs depende de confirmação visual; não há medição elétrica individual de todas as saídas.

---

<div align="center">

**ilumina** · *Tecnologia para cidades mais conscientes.*

<sub>Protótipo acadêmico de iluminação pública inteligente com ESP32 e IoT.</sub>

</div>
