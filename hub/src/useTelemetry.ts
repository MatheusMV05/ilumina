import { useEffect, useRef, useState } from "react";

import { DEMO, demoCheckLamps, demoConfirm, demoSetLamp, demoStartTest, demoState, demoStreet } from "./demo";
import { WATCH_INTERVAL_MS } from "./mqtt/commands";
import { linkFor, type LinkStatus } from "./mqtt/link";
import { useOptionalMqtt } from "./mqtt/MqttProvider";
import { bindPoste, sendCommand, unbindPoste } from "./mqtt/posteLink";
import { topic } from "./mqtt/topics";
import { POSTE_ID } from "./poste";
import { SENSORS, SENSOR_ORDER, indexByCode } from "./sensors";
import type { ByCode, Code, DashboardState, EnergyTally, Health, HistoryPoint, SensorCode, LampControl, SparkPoint, StreetStats } from "./types";

export const POLL_MS = 1000;
export const HISTORY_SECONDS = 300;
export const SPARK_SECONDS = 120;

export type { LinkStatus } from "./mqtt/link";

export interface Telemetry {
  state: DashboardState | null;
  byCode: ByCode | null;
  link: LinkStatus;
  // Séries mantidas fora do estado React: mudam a cada amostra junto com `state`
  history: HistoryPoint[];
  spark: Partial<Record<SensorCode, SparkPoint[]>>;
  energy: EnergyTally;
}

function parse<T>(payload: Uint8Array): T | null {
  try {
    return JSON.parse(new TextDecoder().decode(payload)) as T;
  } catch {
    return null;
  }
}

function trim<T extends { t: number }>(series: T[], seconds: number, now: number) {
  const cutoff = now - seconds * 1000;
  while (series.length && series[0].t < cutoff) series.shift();
}

export function useTelemetry(): Telemetry {
  const client = useOptionalMqtt()?.client ?? null;
  const history = useRef<HistoryPoint[]>([]);
  const spark = useRef<Partial<Record<SensorCode, SparkPoint[]>>>({});
  const lastOk = useRef(0);
  const energy = useRef<EnergyTally>({ since: Date.now(), used: 0, baseline: 0 });
  const [snapshot, setSnapshot] = useState<{ state: DashboardState | null; byCode: ByCode | null; link: LinkStatus }>({
    state: null, byCode: null, link: { kind: "connecting" },
  });

  useEffect(() => {
    let timer: ReturnType<typeof setTimeout>;
    let cancelled = false;

    const record = (d: DashboardState, byCode: ByCode) => {
      const now = Date.now();
      history.current.push({
        t: now,
        ambient: byCode.LDR_AMBIENT.data.value,
        period: d.lighting.is_night === null ? "sem leitura" : d.lighting.is_night ? "noite" : "dia",
        presence: d.lighting.presence_hc || d.lighting.presence_ir,
        light: d.lighting.zones[0],
        mode: d.lighting.mode,
        lampLdr: byCode.LDR_LOCAL.link?.state === "CONNECTED" ? byCode.LDR_LOCAL.data.value : null,
        distance: byCode.ULTRASONIC.link?.state === "CONNECTED" ? byCode.ULTRASONIC.data.distance_cm : null,
        inRange: d.lighting.presence_hc,
        health: Object.fromEntries(d.components.map((c) => [c.code, c.health])) as Partial<Record<Code, Health>>,
      });

      // Base de comparação: poste comum com fotocélula, 100% à noite e apagado de dia.
      // Sem leitura de luz o modo seguro também acende tudo, então conta como noite
      const avgZone = d.lighting.zones.reduce((a, b) => a + b, 0) / d.lighting.zones.length;
      energy.current.used += avgZone;
      energy.current.baseline += d.lighting.is_night === false ? 0 : 100;
      trim(history.current, HISTORY_SECONDS, now);

      for (const code of SENSOR_ORDER) {
        const c = byCode[code];
        const series = (spark.current[code] ??= []);
        const connected = c.link?.state === "CONNECTED";
        // Cada sensor tem seu próprio tipo de dado; o meta correspondente sabe extrair o valor
        const value = connected ? (SENSORS[code].spark as (x: typeof c) => number | null)(c) : null;
        series.push({ t: now, v: value });
        trim(series, SPARK_SECONDS, now);
      }
    };

    const openedAt = Date.now();
    const linkAt = (now: number): LinkStatus => linkFor(lastOk.current, now, openedAt);

    const show = (next: DashboardState, live: boolean) => {
      const byCode = indexByCode(next);
      // Retido pode ser antigo: aparece na tela, mas não entra no histórico nem conta como ao vivo
      if (live) {
        lastOk.current = Date.now();
        record(next, byCode);
      }
      setSnapshot({ state: next, byCode, link: linkAt(Date.now()) });
    };

    if (DEMO) {
      const poll = () => {
        show(demoState(), true);
        timer = setTimeout(poll, POLL_MS);
      };
      poll();
      return () => clearTimeout(timer);
    }
    if (!client || !POSTE_ID) return;

    const stateTopic = topic(POSTE_ID, "state");
    const onMessage = (t: string, payload: Uint8Array, packet: { retain: boolean }) => {
      if (t !== stateTopic || cancelled) return;
      const next = parse<DashboardState>(payload);
      // Logo após o boot o firmware pode publicar "{}"
      if (next?.lighting && Array.isArray(next.components)) show(next, !packet.retain);
    };
    // Avisa o poste que tem alguém assistindo: ele passa a publicar a cada 1 s
    const watch = () => sendCommand({ type: "watch" });

    bindPoste(client, POSTE_ID);
    client.on("message", onMessage);
    client.on("connect", watch);
    client.subscribe(stateTopic, { qos: 1 });
    watch();
    const watchTimer = setInterval(watch, WATCH_INTERVAL_MS);
    // Sem mensagem nova o selo precisa envelhecer sozinho
    const linkTimer = setInterval(() => setSnapshot((prev) => ({ ...prev, link: linkAt(Date.now()) })), 1000);

    return () => {
      cancelled = true;
      clearInterval(watchTimer);
      clearInterval(linkTimer);
      client.off("message", onMessage);
      client.off("connect", watch);
      client.unsubscribe(stateTopic);
      unbindPoste(client);
    };
  }, [client]);

  return { ...snapshot, history: history.current, spark: spark.current, energy: energy.current };
}

export async function startTest(code: Code) {
  if (DEMO) return demoStartTest(code);
  sendCommand({ type: "test", c: code });
}

export async function confirmVisual(code: Code) {
  if (DEMO) return demoConfirm(code);
  sendCommand({ type: "confirm", c: code });
}

// Estatísticas por hora do dia, guardadas no poste. A hora vem do NTP do próprio poste.
export function useStreet() {
  const client = useOptionalMqtt()?.client ?? null;
  const [street, setStreet] = useState<StreetStats | null>(null);

  useEffect(() => {
    if (DEMO) {
      setStreet(demoStreet());
      const timer = setInterval(() => setStreet(demoStreet()), 10000);
      return () => clearInterval(timer);
    }
    if (!client || !POSTE_ID) return;
    const streetTopic = topic(POSTE_ID, "street");
    const onMessage = (t: string, payload: Uint8Array) => {
      if (t !== streetTopic) return;
      const d = parse<StreetStats>(payload);
      // Logo após o boot o firmware ainda não montou o JSON ("{}")
      if (d && Array.isArray(d.hours)) setStreet(d);
    };
    client.on("message", onMessage);
    client.subscribe(streetTopic, { qos: 1 });
    return () => {
      client.off("message", onMessage);
      client.unsubscribe(streetTopic);
    };
  }, [client]);

  const reset = async () => {
    if (!DEMO) sendCommand({ type: "street_reset" });
  };

  return { street, reset };
}

// Comando de uma luminária (zone de 0 a 3). Ligada usa o brilho escolhido; AUTO volta à lógica
export async function setLamp(zone: number, control: LampControl, percent?: number) {
  if (DEMO) return demoSetLamp(zone, control, percent);
  const mode = control.toLowerCase() as "auto" | "off" | "on";
  sendCommand(percent === undefined ? { type: "lamp", z: zone + 1, mode } : { type: "lamp", z: zone + 1, mode, pct: Math.round(percent) });
}

// Pisca um LED por vez (~3 s no total) para ver quais estão de fato no circuito
export async function checkLamps() {
  if (DEMO) return demoCheckLamps();
  sendCommand({ type: "lamps_check" });
}
