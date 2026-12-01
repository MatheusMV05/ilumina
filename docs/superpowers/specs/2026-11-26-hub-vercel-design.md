# Hub na nuvem (Vercel + HiveMQ Cloud): design

Data: 26/11/2026. Branches: `main` (firmware) e `feat/hub-central` (hub).


> **Atualização de 01/12/2026 (prevalece sobre o texto abaixo):** o HiveMQ Cloud Serverless
> fechou para novos clusters e termina em 31/12/2026. O broker passou a ser o **EMQX Cloud
> Serverless**: TLS na 8883 com a raiz DigiCert Global Root G2, WebSocket seguro na 8084
> (`/mqtt`), franquia de 1 GB/mês. Sem ninguém assistindo, `state` sai a cada 5 min e `street`
> a cada 10 min. A estimativa de tráfego abaixo estava errada: parado ~0,25 GB/mês com os
> ritmos novos, mais ~43 MB por hora de painel aberto.

## Intenção

Um hub sempre no ar, publicado na Vercel, onde aparece cada poste que ligou e se
conectou. Pelo hub dá para ver o status do poste (o mesmo painel que hoje roda dentro do
ESP32) e gerenciá-lo (comandar as luminárias, rodar testes). O ESP32 deixa de servir o painel:
ele só liga, entra num dos Wi-Fi do CESAR e se conecta ao hub sozinho.

Por que: gerenciar os postes a distância, sem precisar estar na rede Wi-Fi do poste, e
cumprir o enunciado da disciplina (Wi-Fi + MQTT + dashboard em tempo real, infraestrutura em
nuvem).

## Objetivos

- Ao ligar, o ESP32 entra em `uaifai-brum` ou `uaifai-tiradentes` (o que estiver disponível)
  e se conecta ao broker sem nenhuma ação manual.
- O hub lista os postes conectados (online/offline, saúde resumida) e abre o painel de cada um.
- O painel do hub mostra os mesmos dados do painel atual, em tempo real, e envia os mesmos
  comandos (luminária, verificação dos LEDs, testes, confirmação visual, zerar estatísticas).
- Continua usando MQTT entre o poste e o hub (requisito avaliado).

## Não objetivos

- Servidor ou banco de dados próprio. Não há histórico além do que o painel guarda na memória
  enquanto está aberto (como hoje).
- Alertas por e-mail/Telegram e IPv6 (bônus, ficam para depois).
- Provisionamento de Wi-Fi pelo celular. As redes ficam no `secrets.h`.

## Antiobjetivos (seria falha mesmo funcionando)

- A iluminação depender da internet. Sem Wi-Fi ou broker, o poste segue no controle local e
  o OLED segue mostrando o estado.
- Senha de Wi-Fi ou do broker no repositório (ele é público, por exigência da disciplina).
- Estourar a franquia gratuita do HiveMQ (10 GB/mês) com um poste só.

## Restrições

- Vercel só roda funções curtas: não hospeda broker nem segura conexão MQTT. Por isso o
  broker é o HiveMQ Cloud (plano gratuito Serverless: 100 conexões, 10 GB/mês, mensagens
  retidas expiram em 3 dias, sem SLA).
- HiveMQ Cloud exige TLS: o ESP32 usa porta 8883 com o certificado raiz do Let's Encrypt
  (ISRG Root X1). O navegador usa MQTT sobre WebSocket seguro (`wss://`, porta 8884).
- O ESP32 acerta o relógio (NTP) antes de conectar ao broker. Correção após revisão: o core usado
  não valida datas de certificado, só a cadeia, então essa espera não é exigência do TLS.
  Sem NTP em 60 s, o poste conecta assim mesmo (decidido pelo usuário em 01/12).
- Prazo: relatório e Git em 03/12, apresentação em 12/12.

## Abordagens consideradas

| Abordagem | Escolha |
| :--- | :--- |
| **A. Broker HiveMQ Cloud + painel estático na Vercel falando MQTT direto do navegador** | **Escolhida.** Mantém MQTT, sempre no ar, sem servidor próprio. |
| B. Só HTTPS: ESP32 envia estado para funções da Vercel e busca comandos; estado no Upstash Redis | Descartada: some o MQTT, que a disciplina avalia. |
| C. AWS IoT Core do Learner Lab | Descartada: as sessões do Learner Lab expiram, então o hub não ficaria sempre conectado. |

Divisão de branches escolhida: firmware em `main`, hub em `feat/hub-central` (de onde a
Vercel publica). Os 4 commits locais de `feat/hub-central`, ainda não publicados, são refeitos:
a `CommandInbox` e os tópicos `state`/`street`/`cmd` vão para `main`; o hub Node, o Mosquitto
e o mDNS são descartados.

## Arquitetura

```text
ESP32 (poste) ── MQTT/TLS 8883 ──► HiveMQ Cloud ◄── MQTT/WSS 8884 ── navegador (hub na Vercel)
```

### Tópicos (prefixo `public-lighting/{DEVICE_ID}/`)

| Tópico | Sentido | Conteúdo | Ritmo |
| :--- | :--- | :--- | :--- |
| `availability` | poste → hub | `online` / `offline` (testamento), retido | na conexão e na queda |
| `status` | poste → hub | saúde dos componentes, retido | 60 s |
| `telemetry` | poste → hub | resumo da especificação | 15 s |
| `state` | poste → hub | estado completo do painel, retido | **1 s com alguém assistindo, 30 s sem** |
| `street` | poste → hub | estatísticas da rua, retido | **5 s com alguém assistindo, 60 s sem** |
| `cmd` | hub → poste | comando JSON, QoS 1 | sob demanda |

Comandos em `cmd`: `lamp`, `lamps_check`, `test`, `confirm`, `street_reset`, `time` (já
existem, validados pela `CommandInbox`) e o novo `watch`.

**Ritmo adaptativo:** o painel aberto de um poste envia `{"type":"watch"}` a cada 10 s. O
poste fica no ritmo rápido até 30 s depois do último `watch`. Estimativa: parado, ~0,5 GB/mês
por poste; uma hora por dia de painel aberto soma ~0,6 GB/mês (envio + recebimento).

## Firmware (branch `main`)

- **Wi-Fi:** `WiFiMulti` com a lista `WIFI_NETWORKS` do `secrets.h` (as duas redes do
  CESAR). Reconecta sozinho na que estiver disponível.
- **Sem painel no ESP32:** sai o `DashboardServer`, o `DashboardPage.h` e a rede própria
  (SoftAP). A `CommandInbox` fica, agora alimentada só pelo MQTT.
- **NTP:** depois do Wi-Fi, acerta o relógio (`configTime`, fuso -3 h) antes do MQTT. O
  relógio também alimenta as estatísticas da rua, que hoje recebem a hora do painel.
- **MQTT/TLS:** `WiFiClientSecure` com ISRG Root X1 em `include/Certificates.h` (certificado
  público, pode ser versionado). Host, usuário e senha no `secrets.h`.
- **DEVICE_ID automático:** sem `DEVICE_ID` no `secrets.h`, vira `poste-` + 6 dígitos
  hexadecimais do MAC. Assim qualquer ESP32 gravado com o mesmo firmware aparece como um poste
  novo no hub.
- **Ritmo adaptativo** e comando `watch`, como descrito acima.
- Sai a descoberta por mDNS (o broker agora tem endereço fixo na nuvem).
- Nomes exatos das redes: `uaifai-brum` e `uaifai-tiradentes` (confirmado pelo usuário).
- `secrets.example.h` traz os nomes das redes e o host do broker, nunca as senhas.
- A pasta `web/` fica intocada em `main` até o merge. O README aponta para o hub.

## Hub (branch `feat/hub-central`)

- Parte de `main` já com o firmware novo. `git mv web hub`: o painel React vira o hub.
- Sai o hub Node + Mosquitto + mDNS feito antes (não serve para a Vercel).
- **Transporte:** a camada que hoje faz `fetch("/api/...")` passa a usar `mqtt.js` no
  navegador: assina `state`/`street` do poste aberto e publica em `cmd`. O resto do painel
  (componentes, tipos, gráficos) continua igual.
- **Telas:**
  - **Login:** usuário e senha de uma credencial do HiveMQ só para o painel. A senha é
    digitada, não vai no código publicado. Fica na `sessionStorage` da aba.
  - **Postes:** assina `+/availability`, `+/status` e `+/telemetry`. Cada poste mostra nome,
    online/offline, último contato e saúde resumida. Online = `availability` diz `online`
    e chegou alguma mensagem nos últimos 45 s.
  - **Painel do poste:** o painel atual, em `?poste=ID`. Envia `watch` a cada 10 s enquanto
    aberto. "Sem comunicação" quando não chega `state` por mais de 3 ciclos.
- **Build:** Vite normal (sai o `vite-plugin-singlefile` e o `embed.mjs`, que só existiam
  para caber no ESP32).
- **Vercel:** projeto com Root Directory `hub`, framework Vite, Production Branch
  `feat/hub-central`. Variável `VITE_MQTT_URL` (`wss://<cluster>.hivemq.cloud:8884/mqtt`),
  que não é segredo.

## Segurança

- Duas credenciais no HiveMQ: uma para os postes (no `secrets.h`) e uma para o painel
  (digitada no login). Se o plano gratuito permitir regras por tópico, a do painel só
  publica em `+/cmd`. Não confirmei isso na documentação do plano gratuito.
- Quem tiver a credencial do painel controla as luminárias. Para a demonstração isso basta.
  Fica registrado no relatório como limitação.

## Pré-requisitos do usuário

- Conta no HiveMQ Cloud: criar o cluster Serverless gratuito e as duas credenciais.
  Informar só o endereço do cluster. As senhas vão no `secrets.h` e no login.
- Conta na Vercel ligada ao GitHub. A Vercel publica a cada push em `feat/hub-central`
  (decidido: deploy pelo GitHub, não pela CLI). A branch é enviada ao `origin`.

## Deixado para quem implementar

- Nomes de arquivos/módulos novos, layout da tela de postes (seguindo o visual Frutiger Aero
  atual), textos da interface.
- Detalhes de reconexão do `mqtt.js` e do PubSubClient.
