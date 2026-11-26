# Hub na nuvem (Vercel + HiveMQ Cloud) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O ESP32 entra sozinho num dos Wi-Fi do CESAR, conecta ao HiveMQ Cloud por MQTT/TLS e aparece num hub publicado na Vercel, onde se vê o painel do poste e se comandam as luminárias.

**Architecture:** Firmware em `main`: WiFiMulti, NTP, MQTT/TLS, ritmo de publicação adaptativo por comando `watch`, sem painel embarcado. Hub em `feat/hub-central`: o painel React atual (`web/` → `hub/`) passa a falar MQTT sobre WebSocket direto do navegador, com login, lista de postes e painel por poste. A Vercel publica `hub/` a partir dessa branch.

**Tech Stack:** PlatformIO + Arduino-ESP32 (PubSubClient, ArduinoJson 7, WiFiClientSecure, WiFiMulti), Unity (testes nativos); React 19 + Vite 8 + TypeScript, `mqtt` 5.x no navegador, Vitest; HiveMQ Cloud Serverless; Vercel.

**Spec:** `docs/superpowers/specs/2026-11-26-hub-vercel-design.md`

## Global Constraints

- Redes Wi-Fi, nomes exatos: `uaifai-brum` e `uaifai-tiradenes`, ambas com a senha informada pelo usuário. A senha só existe em `include/secrets.h` (já no `.gitignore`), nunca em arquivo versionado.
- Senhas do broker só em `include/secrets.h` (poste) e digitadas no login (painel). `VITE_MQTT_URL` não é segredo.
- Prefixo de tópicos: `public-lighting/{DEVICE_ID}/`, tópicos `availability`, `status`, `telemetry`, `state`, `street`, `cmd`.
- Ritmos: `state` 1 s assistindo / 30 s sem; `street` 5 s / 60 s; `telemetry` 15 s; `status` 60 s; painel envia `watch` a cada 10 s; janela de "assistindo" = 30 s após o último `watch`.
- Online na lista = `availability == "online"` e alguma mensagem não retida nos últimos 45 s. Painel "sem comunicação" após 3 s sem `state`.
- Portas: ESP32 `8883` (TLS); navegador `wss://<cluster>:8884/mqtt`.
- `DEVICE_ID` padrão: `poste-` + 6 dígitos hexadecimais minúsculos dos 3 últimos bytes do MAC.
- Fuso do NTP: UTC-3 (`-3 * 3600`, sem horário de verão).
- Textos de interface e logs em português.
- Commits sem linha `Co-Authored-By` nem qualquer atribuição a IA.
- Não fazer `git push` sem o usuário confirmar naquele momento.

## Review Focus

1. Senha errada no login: o painel mostra "usuário ou senha inválidos" e volta ao formulário, sem ficar carregando para sempre. Teste em Task 7.
2. `state` retido de dias atrás com o poste desligado: não pode aparecer como online na lista nem como ao vivo no painel. Testes em Task 6.
3. Fechar a aba do painel: o poste volta ao ritmo lento 30 s após o último `watch`, inclusive quando o `millis()` dá a volta. Testes em Task 1.
4. Sem internet no boot (NTP inalcançável): a tarefa de rede não trava, a iluminação segue, e o MQTT só tenta depois do relógio acertado. Verificação manual em Task 2.
5. Poste cai no meio da sessão: o painel aberto mostra "sem comunicação" em até ~3 s e a lista marca offline quando chega o testamento. Teste em Task 6 e verificação em Task 10.

---

## Parte 1: firmware, branch `main`

### Task 0: Reorganizar as branches

Os 4 commits locais de `feat/hub-central` nunca foram publicados. O de firmware (`94c3e2d`: `CommandInbox`, tópicos `state`/`street`/`cmd`, ArduinoJson) é reaproveitado. O resto (hub Node, Mosquitto, mDNS) é descartado.

**Files:** nenhum arquivo novo, só git.

- [ ] **Step 1:** `git tag backup/hub-node feat/hub-central` (rede de segurança local, apagar no fim do plano).
- [ ] **Step 2:** `git switch main && git cherry-pick 94c3e2d`. Esperado: aplica sem conflito.
- [ ] **Step 3:** O spec e este plano estão no disco sem commit e acompanham a troca de branch. Em `main`: `git add docs/superpowers && git commit -m "docs: design e plano do hub na nuvem"`.
- [ ] **Step 4:** `git branch -D feat/hub-central` (a branch é recriada a partir de `main` na Task 5).
- [ ] **Step 5:** `~/.platformio/penv/bin/pio run`. Esperado: `SUCCESS`.

### Task 1: Protocolo do hub em funções puras, com testes nativos

**Files:**
- Create: `lib/HubProtocol/HubProtocol.h`, `lib/HubProtocol/HubProtocol.cpp` (sem `Arduino.h`; só `<stdint.h>`, `<stddef.h>`, `<stdio.h>`)
- Create: `test/test_hub_protocol/test_main.cpp`
- Modify: `platformio.ini` (novo `[env:native]` com `platform = native`, `test_framework = unity`, `lib_compat_mode = off`; `[env:esp32dev]` ganha `test_ignore = *`)

**Interfaces:**
- Produces, em `namespace HubProtocol`:
  - `constexpr uint32_t WATCH_WINDOW_MS = 30000;`
  - `bool isWatched(uint32_t lastWatchMs, bool everWatched, uint32_t nowMs);` (subtração sem sinal, sobrevive à volta do `millis()`)
  - `uint32_t stateIntervalMs(bool watched);` → 1000 / 30000
  - `uint32_t streetIntervalMs(bool watched);` → 5000 / 60000
  - `void formatDeviceId(const uint8_t mac[6], char *out, size_t size);` → `"poste-" + mac[3..5]` em hexa minúsculo

- [ ] **Step 1: Escrever os testes**

```cpp
void test_not_watched_before_first_watch() { TEST_ASSERT_FALSE(HubProtocol::isWatched(0, false, 5000)); }
void test_watched_inside_window() { TEST_ASSERT_TRUE(HubProtocol::isWatched(1000, true, 30999)); }
void test_not_watched_after_window() { TEST_ASSERT_FALSE(HubProtocol::isWatched(1000, true, 31001)); }
void test_window_survives_millis_wrap() { TEST_ASSERT_TRUE(HubProtocol::isWatched(0xFFFFF000u, true, 0x00001000u)); }
void test_intervals() {
  TEST_ASSERT_EQUAL_UINT32(1000, HubProtocol::stateIntervalMs(true));
  TEST_ASSERT_EQUAL_UINT32(30000, HubProtocol::stateIntervalMs(false));
  TEST_ASSERT_EQUAL_UINT32(5000, HubProtocol::streetIntervalMs(true));
  TEST_ASSERT_EQUAL_UINT32(60000, HubProtocol::streetIntervalMs(false));
}
void test_device_id_from_mac() {
  const uint8_t mac[6] = {0x24, 0x6F, 0x28, 0xAB, 0x0C, 0x9E};
  char id[16];
  HubProtocol::formatDeviceId(mac, id, sizeof(id));
  TEST_ASSERT_EQUAL_STRING("poste-ab0c9e", id);
}
```

- [ ] **Step 2:** `~/.platformio/penv/bin/pio test -e native`. Esperado: falha de compilação (`HubProtocol.h` não existe).
- [ ] **Step 3:** Implementar `HubProtocol.h/.cpp` com as assinaturas acima.
- [ ] **Step 4:** `pio test -e native` → 6 testes `PASSED`; `pio run -e esp32dev` → `SUCCESS`.
- [ ] **Step 5:** Commit `feat(firmware): protocolo do hub em funções puras com testes nativos`.

### Task 2: Wi-Fi do CESAR, NTP e MQTT/TLS no HiveMQ Cloud

**Files:**
- Create: `include/Certificates.h` (`ISRG_ROOT_X1_PEM`, `const char[]` PEM)
- Modify: `include/ConnectivityManager.h`, `src/ConnectivityManager.cpp`, `include/AppConfig.h`, `secrets.example.h`, `src/main.cpp` (passar `deviceId()` adiante)

**Interfaces:**
- Consumes: `HubProtocol::formatDeviceId` (Task 1).
- Produces, em `ConnectivityManager`:
  - `const char *deviceId() const;` (o `DEVICE_ID` do `secrets.h` ou o derivado do MAC; usado nos tópicos e no `client id`)
  - `bool clockSynced() const;`
  - `const char *wifiSsid() const;` (rede em que conectou, para OLED e log)
  - `void onWatch(std::function<void(uint32_t nowMs)> callback);` chamado quando chega `{"type":"watch"}` no `cmd`. Responde direto, sem passar pela `CommandInbox` (não aciona nada).
- `secrets.h`: `WIFI_NETWORKS` = lista de `{ssid, senha}` (`#define WIFI_NETWORKS {{"uaifai-brum", "..."}, {"uaifai-tiradenes", "..."}}`), `MQTT_HOST`, `MQTT_PORT 8883`, `MQTT_USERNAME`, `MQTT_PASSWORD`, `DEVICE_ID` opcional. `WIFI_SSID`/`WIFI_PASSWORD` saem.

- [ ] **Step 1:** Obter o certificado raiz que o cluster usa de verdade: `openssl s_client -connect <cluster>:8883 -showcerts </dev/null` e conferir que a cadeia termina em ISRG Root X1. Copiar o PEM oficial de `https://letsencrypt.org/certs/isrgrootx1.pem` para `Certificates.h`. Se a cadeia for outra, usar a raiz dessa cadeia e anotar no comentário do arquivo.
- [ ] **Step 2:** Trocar `WiFi.begin` por `WiFiMulti` (`addAP` para cada item de `WIFI_NETWORKS`; `run()` na tarefa de rede, a cada `WIFI_RETRY_INTERVAL_MS` enquanto desconectado). Remover a descoberta mDNS e `searchingHub()`, e o texto "procurando o hub na rede" do `Diagnostics.cpp`.
- [ ] **Step 3:** NTP: ao conectar o Wi-Fi, `configTime(-3 * 3600, 0, "pool.ntp.org", "time.google.com")`. `clockSynced()` = `time(nullptr) > 1704067200`. O MQTT só tenta conectar com `clockSynced()`. Enquanto não, log `[NTP] Aguardando hora certa` no máximo a cada 5 s, sem bloquear.
- [ ] **Step 4:** `WiFiClientSecure` com `setCACert(ISRG_ROOT_X1_PEM)`, porta `MQTT_PORT`. Diagnóstico do MQTT: "sem hora (NTP)" enquanto `!clockSynced()`.
- [ ] **Step 5:** Hora das estatísticas da rua: no `main.cpp`, na primeira vez que `clockSynced()` ficar verdadeiro, `street.setClock(epochMs, -180)`.
- [ ] **Step 6:** `pio run` → `SUCCESS`. Anotar RAM/Flash no commit.
- [ ] **Step 7: Verificação no hardware.** Antes, o usuário cria no HiveMQ Cloud o cluster Serverless gratuito e duas credenciais (poste e painel) e preenche `include/secrets.h`. `pio run -t upload && pio device monitor`. Esperado no Serial: `[WIFI] Conectado a "uaifai-..."`, hora acertada, `[MQTT] Conectado`. No HiveMQ Cloud (Web Client do console), assinar `public-lighting/#` e ver `availability = online` e `status`.
- [ ] **Step 8: Review Focus 4.** Ligar o ESP32 com as duas redes fora de alcance (ou `WIFI_NETWORKS` com senha errada num build de teste). Esperado: LEDs seguem a lógica local, OLED mostra rede offline, Serial tenta de novo sem travar, nenhum `[MQTT] Conectando` antes da hora.
- [ ] **Step 9:** Commit `feat(firmware): Wi-Fi do CESAR, NTP e MQTT com TLS no HiveMQ Cloud`.

### Task 3: Tirar o painel do ESP32 e publicar no ritmo adaptativo

**Files:**
- Delete: `include/DashboardServer.h`, `src/DashboardServer.cpp`, `include/DashboardPage.h`
- Modify: `src/main.cpp`, `include/AppConfig.h` (saem `DASHBOARD_ENABLED`, `DASHBOARD_AP_*`, `DASHBOARD_STATE_INTERVAL_MS`, `DASHBOARD_PORT`, `HUB_MDNS_*`, `HUB_DISCOVERY_RETRY_MS`, `HUB_STATE_INTERVAL_MS`; `DASHBOARD_JSON_SIZE` fica, renomeado para `STATE_JSON_SIZE`), `src/ConnectivityManager.cpp` (sem SoftAP; `WIFI_STA` sempre), `include/ConnectivityManager.h` (sai `dashboardApActive`)

**Interfaces:**
- Consumes: `HubProtocol::isWatched`, `stateIntervalMs`, `streetIntervalMs` (Task 1); `ConnectivityManager::onWatch` (Task 2).
- Produces: comando `{"type":"watch"}` no `cmd` → poste em ritmo rápido por 30 s.

- [ ] **Step 1:** Apagar os três arquivos e todas as referências (`grep -rn "DASHBOARD_\|DashboardServer\|dashboardAp" src include` vazio no fim).
- [ ] **Step 2:** No `main.cpp`, guardar `lastWatchMs`/`everWatched` (atualizados pelo `onWatch`, variáveis `volatile`) e publicar `state`/`street` nos intervalos de `HubProtocol`. Ao entrar no modo assistido, publicar `state` na hora, sem esperar o intervalo lento.
- [ ] **Step 3:** `pio run` → `SUCCESS`, com a flash menor que os 80,6 % de antes (sai o HTML de ~130 KB).
- [ ] **Step 4: Verificação no hardware.** No Web Client do HiveMQ: sem `watch`, `state` chega a cada ~30 s. Publicar `{"type":"watch"}` em `public-lighting/<id>/cmd`: `state` passa a chegar a cada ~1 s e volta a ~30 s cerca de 30 s depois. Publicar `{"type":"lamp","z":1,"mode":"on","pct":80}`: o LED 1 acende em 80 %.
- [ ] **Step 5:** Commit `feat(firmware): painel sai do ESP32 e publicação segue quem está assistindo`.

### Task 4: Documentação do firmware em `main`

**Files:** Modify `README.md`, `gestao_inteligente_iluminacao_publica_iot.md` (seção 11.3 reescrita: HiveMQ, TLS, NTP, ritmo adaptativo, `watch`, redes do CESAR, `DEVICE_ID` automático; seção 11.1 com `WIFI_NETWORKS`), `secrets.example.h` (já tocado na Task 2: conferir comentários).

- [ ] **Step 1:** README: a seção "Dashboard web" passa a dizer que o painel está no hub (branch `feat/hub-central`, URL da Vercel quando existir), tira as instruções da rede `Iluminacao-IoT`, troca a tabela de tópicos pela do spec e a seção "Hub central" pela arquitetura nova. A pasta `web/` fica intocada em `main`.
- [ ] **Step 2:** Conferir que nenhum arquivo versionado nem o histórico contém a senha do Wi-Fi: buscar com `git log --all -p` e `git grep` pela senha que está em `include/secrets.h` (sem escrevê-la em lugar nenhum). Esperado: nenhuma ocorrência.
- [ ] **Step 3:** Commit `docs: firmware conecta ao hub na nuvem`.

---

## Parte 2: hub, branch `feat/hub-central`

### Task 5: Transformar `web/` no projeto do hub

**Files:**
- `git switch -c feat/hub-central main`, `git mv web hub`
- Modify: `hub/package.json` (`name: "ilumina-hub"`; scripts `dev`, `build: "tsc --noEmit && vite build"`, `test: "vitest run"`, `typecheck`; sai `vite-plugin-singlefile`; entram `mqtt@^5.16.1` e `vitest`), `hub/vite.config.ts` (sem singlefile e sem proxy), `hub/index.html` (título "Ilumina Hub")
- Delete: `hub/scripts/embed.mjs`
- Create: `hub/src/config.ts` exportando `MQTT_URL = import.meta.env.VITE_MQTT_URL as string`, `hub/.env.example` com `VITE_MQTT_URL=wss://SEU-CLUSTER.s1.eu.hivemq.cloud:8884/mqtt`, `hub/src/vite-env.d.ts` tipando `VITE_MQTT_URL`

- [ ] **Step 1:** Aplicar as mudanças acima. `cd hub && npm install && npm run build` → `dist/` com `index.html` + assets separados.
- [ ] **Step 2:** `npm run dev` e abrir `http://localhost:5173/?demo`: o painel em modo demonstração funciona como antes.
- [ ] **Step 3:** Commit `chore(hub): painel React vira o projeto do hub`.

### Task 6: Lógica pura do hub (tópicos, frota, comandos)

**Files:**
- Create: `hub/src/mqtt/topics.ts`, `hub/src/mqtt/fleet.ts`, `hub/src/mqtt/commands.ts`
- Test: `hub/src/mqtt/topics.test.ts`, `hub/src/mqtt/fleet.test.ts`, `hub/src/mqtt/commands.test.ts`

**Interfaces:**
- Produces:
  - `topics.ts`: `PREFIX = "public-lighting"`; `type Kind = "availability" | "status" | "telemetry" | "state" | "street"`; `topic(id: string, kind: Kind | "cmd"): string`; `parseTopic(t: string): { id: string; kind: Kind } | null`; `FLEET_FILTERS = ["public-lighting/+/availability", "public-lighting/+/status", "public-lighting/+/telemetry"]`.
  - `fleet.ts`: `ONLINE_WINDOW_MS = 45000`; `interface PosteEntry { id: string; availability: "online" | "offline" | null; lastLiveAt: number | null; status: unknown | null }`; `type Fleet = Record<string, PosteEntry>`; `applyMessage(fleet: Fleet, id: string, kind: Kind, payload: string, retained: boolean, now: number): Fleet` (imutável); `isOnline(e: PosteEntry, now: number): boolean`; `sortedPostes(fleet: Fleet): PosteEntry[]` (online primeiro, depois por id).
  - `commands.ts`: `type Command` (mesma união do firmware: `lamp`, `lamps_check`, `test`, `confirm`, `time`, `street_reset`, `watch`); `encodeCommand(c: Command): string`; `WATCH_INTERVAL_MS = 10000`; `STALE_AFTER_MS = 3000`.

- [ ] **Step 1: Escrever os testes**

```ts
// topics.test.ts
expect(topic("poste-ab0c9e", "cmd")).toBe("public-lighting/poste-ab0c9e/cmd");
expect(parseTopic("public-lighting/poste-01/state")).toEqual({ id: "poste-01", kind: "state" });
expect(parseTopic("public-lighting/poste-01/cmd")).toBeNull();
expect(parseTopic("outro/poste-01/state")).toBeNull();

// fleet.test.ts
test("mensagem ao vivo deixa o poste online", () => {
  let f = applyMessage({}, "p1", "availability", "online", true, 0);
  f = applyMessage(f, "p1", "telemetry", "{}", false, 1000);
  expect(isOnline(f.p1, 1000 + 45000)).toBe(true);
  expect(isOnline(f.p1, 1000 + 45001)).toBe(false);
});
test("retido antigo não deixa online (Review Focus 2)", () => {
  let f = applyMessage({}, "p1", "availability", "online", true, 0);
  f = applyMessage(f, "p1", "status", "{}", true, 0);
  expect(isOnline(f.p1, 10)).toBe(false);
});
test("testamento offline derruba na hora (Review Focus 5)", () => {
  let f = applyMessage({}, "p1", "telemetry", "{}", false, 0);
  f = applyMessage(f, "p1", "availability", "online", false, 0);
  f = applyMessage(f, "p1", "availability", "offline", false, 1);
  expect(isOnline(f.p1, 2)).toBe(false);
});
test("status inválido não quebra", () => {
  expect(applyMessage({}, "p1", "status", "{nao-json", false, 0).p1.status).toBeNull();
});
test("online primeiro, depois por nome", () => { /* p2 online, p1 offline → ["p2", "p1"] */ });

// commands.test.ts
expect(JSON.parse(encodeCommand({ type: "lamp", z: 1, mode: "on", pct: 80 }))).toEqual({ type: "lamp", z: 1, mode: "on", pct: 80 });
expect(encodeCommand({ type: "watch" })).toBe('{"type":"watch"}');
```

- [ ] **Step 2:** `npm test` → falha (módulos não existem).
- [ ] **Step 3:** Implementar os três módulos com as assinaturas acima.
- [ ] **Step 4:** `npm test` → todos passam; `npm run typecheck` → sem erros.
- [ ] **Step 5:** Commit `feat(hub): tópicos, frota de postes e comandos`.

### Task 7: Conexão MQTT e tela de login

**Files:**
- Create: `hub/src/mqtt/connection.ts`, `hub/src/mqtt/MqttProvider.tsx`, `hub/src/components/Login.tsx`
- Test: `hub/src/mqtt/connection.test.ts`
- Modify: `hub/src/main.tsx` (envolve o app no `MqttProvider`; sem sessão mostra `Login`)

**Interfaces:**
- Consumes: `MQTT_URL` (Task 5).
- Produces:
  - `connectErrorMessage(err: unknown): string` → `"usuário ou senha inválidos"` para erro com `code` 4 ou 5 (CONNACK "bad username or password" / "not authorized"); `"não foi possível alcançar o broker"` para o resto.
  - `SESSION_KEY = "ilumina-hub-login"`; `loadSession(): { username: string; password: string } | null` e `saveSession(s)` / `clearSession()` sobre `sessionStorage`, com `try/catch` (sem storage = sem sessão salva, sem quebrar).
  - `useMqtt(): { client: MqttClient | null; status: "idle" | "connecting" | "connected" | "error"; error: string | null; login(u: string, p: string): void; logout(): void }`.
  - Conexão: `mqtt.connect(MQTT_URL, { username, password, clientId: "ilumina-hub-" + aleatório, reconnectPeriod: 3000, clean: true })`. Erro de autenticação: `client.end()` sem reconectar, `clearSession()`, `status = "error"` com a mensagem, e o `Login` volta a aparecer com ela.

- [ ] **Step 1: Escrever os testes**

```ts
expect(connectErrorMessage(Object.assign(new Error("Connection refused: Not authorized"), { code: 5 }))).toBe("usuário ou senha inválidos");
expect(connectErrorMessage(Object.assign(new Error("Bad username or password"), { code: 4 }))).toBe("usuário ou senha inválidos");
expect(connectErrorMessage(new Error("WebSocket error"))).toBe("não foi possível alcançar o broker");
expect(loadSession()).toBeNull(); // com sessionStorage.getItem lançando erro (vi.spyOn)
```

- [ ] **Step 2:** `npm test` → falha.
- [ ] **Step 3:** Implementar `connection.ts`, o provider e o `Login` (campos usuário e senha, botão "Entrar", mensagem de erro, visual do Shell atual).
- [ ] **Step 4:** `npm test` passa. Verificação manual com `VITE_MQTT_URL` apontando para o cluster: senha errada mostra "usuário ou senha inválidos" e volta ao formulário (Review Focus 1); senha certa entra.
- [ ] **Step 5:** Commit `feat(hub): login e conexão MQTT pelo navegador`.

### Task 8: Tela de postes

**Files:**
- Create: `hub/src/components/PostesView.tsx`, `hub/src/mqtt/useFleet.ts`
- Modify: `hub/src/main.tsx` (sem `?poste=` na URL mostra `PostesView`; com ele, o painel atual)

**Interfaces:**
- Consumes: `FLEET_FILTERS`, `parseTopic` (Task 6), `applyMessage`, `isOnline`, `sortedPostes` (Task 6), `useMqtt` (Task 7).
- Produces: `useFleet(): { postes: PosteEntry[]; now: number }`, reavaliado a cada 5 s para o online expirar sem mensagem nova.

- [ ] **Step 1:** `useFleet` assina `FLEET_FILTERS` (QoS 1) e aplica cada mensagem com `packet.retain`. Desassina ao desmontar.
- [ ] **Step 2:** `PostesView`: um cartão por poste com nome, selo online/offline, "visto há X" (`fmtDur`), resumo de saúde do `status` (`summary`: NORMAL / ALERTS / SAFE_MODE com os textos de `sensors.ts`) e link `?poste=<id>`. Lista vazia: "Nenhum poste conectado ainda. Ligue um ESP32 numa das redes do CESAR."
- [ ] **Step 3:** `npm run build` sem erros. Verificação: com o ESP32 ligado, o poste aparece online. Desligado da tomada, fica offline em até ~45 s.
- [ ] **Step 4:** Commit `feat(hub): lista de postes conectados`.

### Task 9: Painel do poste lendo MQTT

**Files:**
- Modify: `hub/src/useTelemetry.ts` (sai `api()`, `fetch` e polling; entra assinatura MQTT), `hub/src/App.tsx` (texto do `Loading`, botão "Voltar aos postes"), `hub/src/components/Shell.tsx:168` (barra de status mostra o id do poste em vez de "Rede Iluminacao-IoT")

**Interfaces:**
- Consumes: `topic`, `encodeCommand`, `WATCH_INTERVAL_MS`, `STALE_AFTER_MS` (Task 6); `useMqtt` (Task 7).
- Produces: as mesmas exportações de hoje (`useTelemetry`, `useStreet`, `startTest`, `confirmVisual`, `setLamp`, `checkLamps`, `LinkStatus`), agora sobre MQTT. O `DEMO` continua funcionando sem conexão.

- [ ] **Step 1:** `useTelemetry` assina `topic(id, "state")`. Cada mensagem passa pelo mesmo `record()` de hoje. Mensagem retida é mostrada (é o último estado conhecido), mas `link` só vira `live` com uma mensagem não retida. `stale` após `STALE_AFTER_MS` sem `state` (Review Focus 2 e 5).
- [ ] **Step 2:** Enquanto o painel estiver montado, publicar `encodeCommand({ type: "watch" })` em `topic(id, "cmd")` na montagem e a cada `WATCH_INTERVAL_MS`.
- [ ] **Step 3:** `useStreet` assina `topic(id, "street")`. O acerto de hora (`/api/time`) sai, já que o poste agora usa NTP. "Zerar estatísticas" publica `street_reset`.
- [ ] **Step 4:** `startTest`, `confirmVisual`, `setLamp`, `checkLamps` publicam o comando equivalente (QoS 1). Sem conexão, não fazem nada, e o selo de link já mostra o problema.
- [ ] **Step 5:** `npm test && npm run build` sem erros. Verificação com o ESP32: painel ao vivo (~1 s), comando de luminária acende o LED, fechar a aba faz o `state` voltar a ~30 s no Web Client do HiveMQ (Review Focus 3).
- [ ] **Step 6:** Commit `feat(hub): painel do poste em tempo real por MQTT`.

### Task 10: Deploy na Vercel

**Files:** Create `hub/vercel.json` (`{"framework": "vite", "buildCommand": "npm run build", "outputDirectory": "dist"}`), `hub/README.md` (como rodar, variáveis, login, deploy).

- [ ] **Step 1:** Commitar `vercel.json` e o README: `chore(hub): configuração da Vercel`.
- [ ] **Step 2:** **Pedir confirmação ao usuário** e então `git push -u origin feat/hub-central` (e `git push origin main` com os commits da Parte 1).
- [ ] **Step 3: Usuário, no painel da Vercel:** importar `MatheusMV05/ilumina`, Root Directory `hub`, variável `VITE_MQTT_URL`, e em Settings → Git definir a Production Branch como `feat/hub-central`.
- [ ] **Step 4:** Verificação na URL publicada: login, lista com o poste online, painel ao vivo, comando de luminária funcionando, poste desligado vira "sem comunicação" (Review Focus 5).
- [ ] **Step 5:** `git tag -d backup/hub-node`. Atualizar o README de `main` com a URL do hub e commitar `docs: link do hub publicado`.
