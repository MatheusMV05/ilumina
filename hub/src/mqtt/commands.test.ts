import { expect, test } from "vitest";

import { encodeCommand, STALE_AFTER_MS, WATCH_INTERVAL_MS } from "./commands";

test("comandos no formato que o firmware aceita", () => {
  expect(JSON.parse(encodeCommand({ type: "lamp", z: 1, mode: "on", pct: 80 }))).toEqual({ type: "lamp", z: 1, mode: "on", pct: 80 });
  expect(encodeCommand({ type: "watch" })).toBe('{"type":"watch"}');
  expect(JSON.parse(encodeCommand({ type: "test", c: "LDR_AMBIENT" }))).toEqual({ type: "test", c: "LDR_AMBIENT" });
});

test("ritmos do protocolo", () => {
  expect(WATCH_INTERVAL_MS).toBe(10000);
  expect(STALE_AFTER_MS).toBe(5000);
});
