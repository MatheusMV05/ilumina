// Comandos aceitos pelo firmware no tópico cmd (src/ConnectivityManager.cpp, onMessage)
export type Command =
  | { type: "lamp"; z: number; mode: "auto" | "off" | "on"; pct?: number }
  | { type: "lamps_check" }
  | { type: "test" | "confirm"; c: string }
  | { type: "time"; ms: number; tz: number }
  | { type: "street_reset" }
  | { type: "watch" };

// O painel aberto avisa o poste a cada 10 s; o poste publica rápido por 30 s após o último aviso
export const WATCH_INTERVAL_MS = 10000;
// Painel assistindo recebe state a cada 1 s; a verificação dos LEDs para o poste
// por ~3 s, então só conta como sem comunicação depois de 5 s
export const STALE_AFTER_MS = 5000;
// Prazo para o primeiro state ao vivo depois de abrir o painel
export const FIRST_STATE_MS = 10000;

export function encodeCommand(c: Command): string {
  return JSON.stringify(c);
}
