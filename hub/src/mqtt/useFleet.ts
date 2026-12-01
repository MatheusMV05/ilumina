import { useEffect, useState } from "react";

import { applyMessage, sortedPostes, type Fleet, type PosteEntry } from "./fleet";
import { useMqtt } from "./MqttProvider";
import { FLEET_FILTERS, parseTopic } from "./topics";

// Reavalia o "online" mesmo sem mensagem nova, para um poste que sumiu ficar offline
const TICK_MS = 5000;

export function useFleet(): { postes: PosteEntry[]; now: number; openedAt: number } {
  const { client } = useMqtt();
  const [fleet, setFleet] = useState<Fleet>({});
  const [now, setNow] = useState(() => Date.now());
  const [openedAt] = useState(now);

  useEffect(() => {
    if (!client) return;
    const onMessage = (t: string, payload: Uint8Array, packet: { retain: boolean }) => {
      const parsed = parseTopic(t);
      if (!parsed || parsed.kind === "state" || parsed.kind === "street") return;
      const text = new TextDecoder().decode(payload);
      setFleet((f) => applyMessage(f, parsed.id, parsed.kind, text, packet.retain, Date.now()));
    };
    client.on("message", onMessage);
    client.subscribe(FLEET_FILTERS, { qos: 1 });
    return () => {
      client.off("message", onMessage);
      client.unsubscribe(FLEET_FILTERS);
    };
  }, [client]);

  useEffect(() => {
    const timer = setInterval(() => setNow(Date.now()), TICK_MS);
    return () => clearInterval(timer);
  }, []);

  return { postes: sortedPostes(fleet, now), now, openedAt };
}
