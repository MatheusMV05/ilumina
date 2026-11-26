import { expect, test } from "vitest";

import { linkFor } from "./link";

test("antes do primeiro estado ao vivo: conectando", () => {
  expect(linkFor(0, 50_000)).toEqual({ kind: "connecting" });
});

test("ao vivo até 3 s sem estado novo", () => {
  expect(linkFor(10_000, 12_999)).toEqual({ kind: "live" });
});

test("poste parou de enviar: sem resposta, com a idade", () => {
  expect(linkFor(10_000, 13_000)).toEqual({ kind: "stale", ageMs: 3_000 });
  expect(linkFor(10_000, 70_000)).toEqual({ kind: "stale", ageMs: 60_000 });
});
