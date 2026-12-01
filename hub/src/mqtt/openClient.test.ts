import { expect, test } from "vitest";

import { openClient } from "./openClient";

test("endereço malformado devolve null em vez de lançar erro", () => {
  expect(openClient("cluster-sem-protocolo", { username: "a", password: "b" })).toBeNull();
});
