import { expect, test } from "vitest";

import { applyMessage, isOnline, ONLINE_WINDOW_MS, sortedPostes } from "./fleet";

test("mensagem ao vivo deixa o poste online por 45 s", () => {
  expect(ONLINE_WINDOW_MS).toBe(45000);
  let f = applyMessage({}, "p1", "availability", "online", true, 0);
  f = applyMessage(f, "p1", "telemetry", "{}", false, 1000);
  expect(isOnline(f.p1, 1000 + 45000)).toBe(true);
  expect(isOnline(f.p1, 1000 + 45001)).toBe(false);
});

test("retido antigo não deixa online", () => {
  let f = applyMessage({}, "p1", "availability", "online", true, 0);
  f = applyMessage(f, "p1", "status", '{"summary":"NORMAL"}', true, 0);
  expect(isOnline(f.p1, 10)).toBe(false);
  expect(f.p1.status).toEqual({ summary: "NORMAL" });
});

test("testamento offline derruba na hora", () => {
  let f = applyMessage({}, "p1", "telemetry", "{}", false, 0);
  f = applyMessage(f, "p1", "availability", "online", false, 0);
  f = applyMessage(f, "p1", "availability", "offline", false, 1);
  expect(isOnline(f.p1, 2)).toBe(false);
  expect(f.p1.availability).toBe("offline");
});

test("status inválido não quebra", () => {
  expect(applyMessage({}, "p1", "status", "{nao-json", false, 0).p1.status).toBeNull();
});

test("não altera a frota anterior", () => {
  const before = applyMessage({}, "p1", "telemetry", "{}", false, 0);
  const after = applyMessage(before, "p1", "telemetry", "{}", false, 5);
  expect(before.p1.lastLiveAt).toBe(0);
  expect(after.p1.lastLiveAt).toBe(5);
});

test("online primeiro, depois por nome", () => {
  let f = applyMessage({}, "p1", "availability", "offline", false, 0);
  f = applyMessage(f, "p3", "availability", "online", false, 0);
  f = applyMessage(f, "p3", "telemetry", "{}", false, 0);
  f = applyMessage(f, "p2", "availability", "online", false, 0);
  f = applyMessage(f, "p2", "telemetry", "{}", false, 0);
  expect(sortedPostes(f, 10).map((p) => p.id)).toEqual(["p2", "p3", "p1"]);
});
