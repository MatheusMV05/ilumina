import { FIRST_STATE_MS, STALE_AFTER_MS } from "./commands";

export type LinkStatus = { kind: "connecting" } | { kind: "live" } | { kind: "stale"; ageMs: number };

// Selo de conexão do painel. lastLiveMs = chegada do último state não retido (0 = nenhum ainda).
export function linkFor(lastLiveMs: number, now: number, openedMs: number): LinkStatus {
  if (!lastLiveMs) {
    const waited = now - openedMs;
    return waited < FIRST_STATE_MS ? { kind: "connecting" } : { kind: "stale", ageMs: waited };
  }
  const age = now - lastLiveMs;
  return age < STALE_AFTER_MS ? { kind: "live" } : { kind: "stale", ageMs: age };
}
