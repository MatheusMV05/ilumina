import { afterEach, expect, test, vi } from "vitest";

import { clearSession, connectErrorMessage, loadSession, saveSession, SESSION_KEY } from "./connection";

afterEach(() => vi.unstubAllGlobals());

const withCode = (message: string, code: number) => Object.assign(new Error(message), { code });

test("senha errada vira mensagem clara (MQTT 3.1.1 e 5)", () => {
  expect(connectErrorMessage(withCode("Connection refused: Not authorized", 5))).toBe("usuário ou senha inválidos");
  expect(connectErrorMessage(withCode("Connection refused: Bad username or password", 4))).toBe("usuário ou senha inválidos");
  expect(connectErrorMessage(withCode("Bad User Name or Password", 134))).toBe("usuário ou senha inválidos");
  expect(connectErrorMessage(withCode("Not authorized", 135))).toBe("usuário ou senha inválidos");
});

test("outros erros: broker inalcançável", () => {
  expect(connectErrorMessage(new Error("WebSocket error"))).toBe("não foi possível alcançar o broker");
  expect(connectErrorMessage("x")).toBe("não foi possível alcançar o broker");
});

test("sessão guardada na aba", () => {
  const store = new Map<string, string>();
  vi.stubGlobal("sessionStorage", {
    getItem: (k: string) => store.get(k) ?? null,
    setItem: (k: string, v: string) => void store.set(k, v),
    removeItem: (k: string) => void store.delete(k),
  });
  expect(loadSession()).toBeNull();
  saveSession({ username: "painel", password: "segredo" });
  expect(store.has(SESSION_KEY)).toBe(true);
  expect(loadSession()).toEqual({ username: "painel", password: "segredo" });
  clearSession();
  expect(loadSession()).toBeNull();
});

test("sem storage (aba privada, bloqueio) não quebra", () => {
  vi.stubGlobal("sessionStorage", {
    getItem: () => { throw new Error("bloqueado"); },
    setItem: () => { throw new Error("bloqueado"); },
    removeItem: () => { throw new Error("bloqueado"); },
  });
  expect(loadSession()).toBeNull();
  expect(() => saveSession({ username: "a", password: "b" })).not.toThrow();
  expect(() => clearSession()).not.toThrow();
});

test("sessão corrompida é ignorada", () => {
  vi.stubGlobal("sessionStorage", { getItem: () => "{nao-json", setItem() {}, removeItem() {} });
  expect(loadSession()).toBeNull();
});
