import { expect, test } from "vitest";

import { linkFor } from "./link";

test("espera o primeiro estado ao vivo por 10 s", () => {
  expect(linkFor(0, 59_999, 50_000)).toEqual({ kind: "connecting" });
});

test("só dado retido e nada ao vivo em 10 s: sem resposta", () => {
  expect(linkFor(0, 60_000, 50_000)).toEqual({ kind: "stale", ageMs: 10_000 });
});

test("ao vivo até 5 s sem estado novo (a verificação dos LEDs para o poste por ~3 s)", () => {
  expect(linkFor(10_000, 14_999, 0)).toEqual({ kind: "live" });
});

test("poste parou de enviar: sem resposta, com a idade", () => {
  expect(linkFor(10_000, 15_000, 0)).toEqual({ kind: "stale", ageMs: 5_000 });
});
