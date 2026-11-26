import { expect, test } from "vitest";

import { FLEET_FILTERS, parseTopic, topic } from "./topics";

test("monta o tópico do poste", () => {
  expect(topic("poste-ab0c9e", "cmd")).toBe("public-lighting/poste-ab0c9e/cmd");
  expect(topic("poste-01", "state")).toBe("public-lighting/poste-01/state");
});

test("lê só os tópicos que o hub conhece", () => {
  expect(parseTopic("public-lighting/poste-01/state")).toEqual({ id: "poste-01", kind: "state" });
  expect(parseTopic("public-lighting/poste-01/cmd")).toBeNull();
  expect(parseTopic("outro/poste-01/state")).toBeNull();
  expect(parseTopic("public-lighting/poste-01/state/extra")).toBeNull();
});

test("filtros da lista de postes", () => {
  expect(FLEET_FILTERS).toEqual([
    "public-lighting/+/availability",
    "public-lighting/+/status",
    "public-lighting/+/telemetry",
  ]);
});
