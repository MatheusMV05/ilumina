import type { Kind } from "./topics";

// Sem mensagem nova nesse tempo, o poste conta como sem comunicação. A telemetria sai a
// cada 15 s; 45 s tolera duas perdas antes de marcar offline.
export const ONLINE_WINDOW_MS = 45000;

export interface PosteEntry {
  id: string;
  availability: "online" | "offline" | null;
  // Última mensagem não retida. Retida pode ter dias (o broker guarda por até 3) e não
  // prova que o poste está vivo.
  lastLiveAt: number | null;
  status: unknown | null;
}

export type Fleet = Record<string, PosteEntry>;

function parseJson(payload: string): unknown | null {
  try {
    return JSON.parse(payload);
  } catch {
    return null;
  }
}

export function applyMessage(fleet: Fleet, id: string, kind: Kind, payload: string, retained: boolean, now: number): Fleet {
  const prev: PosteEntry = fleet[id] ?? { id, availability: null, lastLiveAt: null, status: null };
  const next: PosteEntry = { ...prev };
  if (!retained) next.lastLiveAt = now;
  if (kind === "availability") next.availability = payload === "online" ? "online" : payload === "offline" ? "offline" : null;
  if (kind === "status") next.status = parseJson(payload);
  return { ...fleet, [id]: next };
}

export function isOnline(e: PosteEntry, now: number): boolean {
  // O "online" retido expira em 3 dias no broker, então só o "offline" explícito derruba
  return e.availability !== "offline" && e.lastLiveAt !== null && now - e.lastLiveAt <= ONLINE_WINDOW_MS;
}

export function sortedPostes(fleet: Fleet, now: number): PosteEntry[] {
  return Object.values(fleet).sort((a, b) => {
    const online = Number(isOnline(b, now)) - Number(isOnline(a, now));
    return online || a.id.localeCompare(b.id);
  });
}

// Logo que a lista abre só há mensagens retidas: até 45 s ainda não dá para dizer que o poste caiu
export function presence(e: PosteEntry, now: number, openedAt: number): "online" | "checking" | "offline" {
  if (isOnline(e, now)) return "online";
  const waiting = e.availability !== "offline" && e.lastLiveAt === null && now - openedAt <= ONLINE_WINDOW_MS;
  return waiting ? "checking" : "offline";
}
