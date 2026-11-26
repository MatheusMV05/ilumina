// Tópicos do firmware (src/ConnectivityManager.cpp): public-lighting/{DEVICE_ID}/{tipo}
export const PREFIX = "public-lighting";

export type Kind = "availability" | "status" | "telemetry" | "state" | "street";
const KINDS: readonly string[] = ["availability", "status", "telemetry", "state", "street"];

export function topic(id: string, kind: Kind | "cmd"): string {
  return `${PREFIX}/${id}/${kind}`;
}

// null para tópicos que o hub não lê (cmd, outros prefixos, níveis a mais)
export function parseTopic(t: string): { id: string; kind: Kind } | null {
  const parts = t.split("/");
  if (parts.length !== 3 || parts[0] !== PREFIX || !parts[1] || !KINDS.includes(parts[2])) return null;
  return { id: parts[1], kind: parts[2] as Kind };
}

// Lista de postes: mensagens leves de todos; state e street só do poste aberto
export const FLEET_FILTERS = [topic("+", "availability"), topic("+", "status"), topic("+", "telemetry")];
