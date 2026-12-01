<div align="center">

<img src=".github/assets/ilumina-frutiger-aero.svg" alt="Ilumina: banner Frutiger Aero com céu azul, paisagem verde e poste de iluminação conectado" width="100%">

<br>

**Uma cidade mais inteligente começa pela luz.**

Um protótipo de iluminação pública adaptativa com **ESP32, sensores, diagnóstico integrado e monitoramento em tempo real**.

[![ESP32](https://img.shields.io/badge/ESP32-IoT-178AB2?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-Firmware-30A3C4?style=for-the-badge&logo=platformio&logoColor=white)](https://platformio.org/)
[![Arduino](https://img.shields.io/badge/Arduino-C%2B%2B-17AC9C?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Hub](https://img.shields.io/badge/Hub-online-0B7285?style=for-the-badge&logo=vercel&logoColor=white)](https://ilumina-nu.vercel.app/)
![Status](https://img.shields.io/badge/status-protótipo_acadêmico-76CD8B?style=for-the-badge)

### 🌐 [Acessar o hub](https://ilumina-nu.vercel.app/) · [Ver demonstração sem login](https://ilumina-nu.vercel.app/?demo)

[Visão geral](#-visão-geral) · [Funcionamento](#-como-funciona) · [Instalação](#-começando) · [Hub](#-hub-na-nuvem) · [MQTT](#-tópicos-mqtt) · [Hardware](#-hardware-e-pinagem) · [Documentação](#-documentação)

</div>

---

## 🌿 Visão geral

O **Ilumina** é um projeto acadêmico de **gestão inteligente da iluminação pública com IoT**. Em vez de manter as luminárias na potência máxima o tempo todo, o sistema adapta sua intensidade à luminosidade ambiente e à presença de pessoas ou objetos.

Um **ESP32** lê os sensores, controla **quatro LEDs que simulam postes**, mostra informações no **display OLED SSD1306** e se conecta sozinho, por **MQTT com TLS**, a um [**hub na nuvem**](https://ilumina-nu.vercel.app/) (Vercel + EMQX Cloud), onde cada poste conectado aparece com seu painel e pode ser gerenciado a distância.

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

### 2. Confira a configuração

O arquivo [`include/secrets.h`](include/secrets.h) já vem no repositório com as redes Wi-Fi (`uaifai-brum` e `uaifai-tiradentes`) e a conexão com o EMQX Cloud: **não é preciso editar nada** para ligar o poste ao hub do projeto.

Para usar outra rede ou outro broker, altere estas definições (o modelo sem senhas está em [`secrets.example.h`](secrets.example.h)):

| Definição | O que é |
| :--- | :--- |
| `WIFI_NETWORKS` | Redes conhecidas, em 2,4 GHz. O poste tenta a de sinal mais forte e, se falhar, as outras em rodízio |
| `MQTT_HOST` / `MQTT_PORT` | Endereço do broker e porta TLS (`8883`) |
| `MQTT_USERNAME` / `MQTT_PASSWORD` | Credencial do poste no broker |
| `DEVICE_ID` | Opcional. Sem ela, o nome é `poste-` + final do MAC, e cada placa aparece sozinha no hub |

Com outro broker, troque também o certificado raiz em [`include/Certificates.h`](include/Certificates.h).

> [!CAUTION]
> `include/secrets.h` é versionado por decisão do grupo, e o repositório é público: tudo o que for commitado nele fica visível para qualquer pessoa.

### 3. Compile e envie ao ESP32

```bash
pio device list                                        # descubra a porta
pio run -e esp32dev -t upload --upload-port PORTA
pio device monitor -b 115200 --port PORTA
```

Sem `--upload-port`, vale a porta do [`platformio.ini`](platformio.ini) (`/dev/ttyUSB0`, Linux). No macOS costuma ser `/dev/cu.usbserial-*` e, no Windows, `COMx`.

Ao ligar, o monitor serial mostra `[REDE] Nome deste poste`, `[WIFI] Conectado`, `[NTP] Hora acertada` e `[MQTT] Conectado`. A partir daí o poste aparece no hub.

As dependências, incluindo **Adafruit SSD1306**, **Adafruit GFX**, **DHT sensor library**, **Adafruit Unified Sensor** **PubSubClient** e **ArduinoJson**, são gerenciadas pelo PlatformIO.

## 🫧 Hub na nuvem

### 🌐 [ilumina-nu.vercel.app](https://ilumina-nu.vercel.app/)

O hub é a central de gerenciamento dos postes. Ele substitui o painel que antes rodava dentro do ESP32 (na rede `Iluminacao-IoT`, em `192.168.4.1`) e pode ser aberto de qualquer lugar.

| | |
| :--- | :--- |
| **Site** | [https://ilumina-nu.vercel.app/](https://ilumina-nu.vercel.app/) |
| **Demonstração sem login** | [https://ilumina-nu.vercel.app/?demo](https://ilumina-nu.vercel.app/?demo) (painel de um poste com dados simulados) |
| **Código** | Pasta `hub/` da branch [`feat/hub-central`](https://github.com/MatheusMV05/ilumina/tree/feat/hub-central/hub) |
| **Tecnologias** | React, TypeScript, Vite e MQTT.js |
| **Hospedagem** | Vercel (site estático, sem servidor próprio) |
| **Broker** | EMQX Cloud Serverless |

### Acesso padrão

| Usuário | Senha |
| :--- | :--- |
| `painel` | `123` |

Use esses dados na tela de login do [hub](https://ilumina-nu.vercel.app/).

### Como se conecta

```mermaid
flowchart LR
    P1["Poste 1 · ESP32"] <-->|"MQTT/TLS 8883"| E["EMQX Cloud"]
    P2["Poste N · ESP32"] <-->|"MQTT/TLS 8883"| E
    E <-->|"MQTT/WSS 8084"| N["Navegador"]
    V["Vercel"] -->|"entrega o site"| N
```

Ao ligar, o poste:

1. entra em `uaifai-brum` ou `uaifai-tiradentes`;
2. acerta o relógio por NTP (espera até 60 s e depois conecta assim mesmo);
3. conecta ao EMQX Cloud com TLS e passa a aparecer no hub.

Sem internet, a iluminação segue funcionando e o OLED segue mostrando o estado; só o hub fica sem dados.

### O que dá para fazer

| Tela | Conteúdo |
| :--- | :--- |
| **Login** | Usuário e senha cadastrados no EMQX Cloud |
| **Postes** | Todos os postes, com estado da conexão, último contato e resumo da saúde |
| **Rua** | Movimento, barulho e clima por hora do dia, guardados no poste |
| **Energia** | Luminárias, motivo da decisão de iluminação, economia estimada e gráficos dos últimos 5 minutos |
| **Manutenção** | Saúde e leituras dos sensores, pendências e testes práticos |

Cada luminária pode ficar em **Auto**, **Desligada** ou **Ligada** (com brilho ajustável), e **Verificar LEDs** pisca uma por vez para achar falhas. Além disso, o poste repete essa verificação sozinho a cada 30 s. Comandos manuais valem até voltar para **Auto** ou o poste reiniciar.

### Estados da conexão

| Onde | Estado | Significado |
| :--- | :--- | :--- |
| Lista | **Conectado** | Mensagem recebida nos últimos 45 s |
| Lista | **Verificando...** | Lista recém-aberta, aguardando o poste por até 45 s |
| Lista | **Sem comunicação** | O broker avisou a queda ou o prazo acabou |
| Painel | **Atualizado agora** | Recebendo dados ao vivo |
| Painel | **Conectando** | Aguardando o primeiro dado por até 10 s |
| Painel | **Sem resposta há X** | Mais de 5 s sem dados |
| Painel | **Último estado conhecido** | Os dados na tela são antigos, guardados pelo broker |

### Login e segurança

O hub não tem banco de usuários. O login é conferido pelo EMQX Cloud, e os usuários são criados no console dele em **Access Control > Authentication**: um para os postes (`include/secrets.h`) e outro para as pessoas, digitado no site. A senha digitada não vai no código: fica na `sessionStorage` do navegador até sair ou fechar a aba.

> [!WARNING]
> Quem tem uma credencial válida pode ver e comandar os postes, e as duas credenciais (a do painel e a do poste) estão públicas neste repositório. Isso é aceitável para a demonstração acadêmica. Em uso real, seria preciso trocá-las, retirá-las do repositório e limitar cada usuário por tópico. O core do ESP32 usado valida a cadeia do certificado do broker, mas não as datas.

### Rodar o hub localmente

Requer Node.js 24.

```bash
git switch feat/hub-central
cd hub
npm ci
npm run dev        # http://localhost:5173 (com ?demo, dados simulados)
npm test           # testes unitários
npm run build      # gera hub/dist
```

O endereço do broker está em `hub/.env.production`, usado no build. No `npm run dev`, copie-o para o ambiente local com `cp .env.production .env.local`. Variáveis `VITE_*` ficam públicas no site: **nunca coloque senha nelas**.

### Organização do código do hub

```text
hub/
├── src/
│   ├── main.tsx          # Entrada: login, lista ou painel do poste
│   ├── App.tsx           # Painel de um poste
│   ├── useTelemetry.ts   # Dados ao vivo e comandos
│   ├── types.ts          # Formato dos dados enviados pelo firmware
│   ├── demo.ts           # Dados simulados (?demo)
│   ├── components/       # Telas, gráficos e cartões
│   └── mqtt/             # Conexão, tópicos, comandos e lista de postes (com testes)
├── .env.production       # Endereço do broker
└── vercel.json           # Configuração do deploy
```

### Publicação

A Vercel publica a branch `feat/hub-central`, e o `vercel.json` na raiz dessa branch define a instalação e o build dentro de `hub/`. A `main` guarda só o firmware: alterações nela vão para o hub com merge de `main` em `feat/hub-central`, **nunca o contrário**.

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
| `cmd` | hub → poste | comandos JSON (`lamp`, `lamps_check`, `test`, `confirm`, `street_reset`, `time`, `watch`) | sob demanda |

O painel aberto envia `{"type":"watch"}` a cada 10 s. O poste só publica rápido até 30 s depois do último, o que mantém o uso dentro da franquia gratuita do EMQX (1 GB/mês). Exemplos:

```json
{"type":"lamp","z":1,"mode":"on","pct":80}
{"type":"lamps_check"}
{"type":"test","c":"LDR_AMBIENT"}
```

Os comandos são validados no poste (`src/CommandInbox.cpp`) antes de chegar à iluminação.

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
│   ├── secrets.h             # Wi-Fi e broker (versionado)
│   ├── Certificates.h        # Certificado raiz do broker (público)
│   └── Telemetry.h           # Estados em JSON
├── src/                      # Implementações C++ e main.cpp
├── lib/HubProtocol/          # Regras do protocolo com o hub (testadas no PC)
├── web-prototipo/            # Protótipo do painel que rodava na ESP, com dados simulados
├── docs/                     # Design e plano do hub
├── test/                     # pio test -e native
├── platformio.ini
├── secrets.example.h         # Modelo de configuração, sem senhas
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
| [Hub publicado](https://ilumina-nu.vercel.app/) | Central de gerenciamento dos postes |
| [Código do hub](https://github.com/MatheusMV05/ilumina/tree/feat/hub-central/hub) | Fonte do hub, na branch `feat/hub-central` |
| [Design do hub](docs/superpowers/specs/2026-11-26-hub-vercel-design.md) | Decisões de arquitetura |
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
