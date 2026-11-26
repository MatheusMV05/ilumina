import { STALE_AFTER_MS } from "./commands";

export type LinkStatus = { kind: "connecting" } | { kind: "live" } | { kind: "stale"; ageMs: number };

// Selo de conexão do painel. lastLiveMs = chegada do último state não retido (0 = nenhum ainda).
export function linkFor(lastLiveMs: number, now: number): LinkStatus {
  if (!lastLiveMs) return { kind: "connecting" };
  const age = now - lastLiveMs;
  return age < STALE_AFTER_MS ? { kind: "live" } : { kind: "stale", ageMs: age };
}
