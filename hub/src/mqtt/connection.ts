// Sessão do painel e tradução dos erros de conexão com o broker.

export interface Session {
  username: string;
  password: string;
}

// Fica só na aba: fechar a aba encerra o login
export const SESSION_KEY = "ilumina-hub-login";

// CONNACK de credencial recusada: 4/5 no MQTT 3.1.1, 134/135 no MQTT 5
const AUTH_CODES = new Set([4, 5, 134, 135]);

export function isAuthError(err: unknown): boolean {
  const code = (err as { code?: unknown } | null)?.code;
  return typeof code === "number" && AUTH_CODES.has(code);
}

export function connectErrorMessage(err: unknown): string {
  return isAuthError(err) ? "usuário ou senha inválidos" : "não foi possível alcançar o broker";
}

export function loadSession(): Session | null {
  try {
    const raw = sessionStorage.getItem(SESSION_KEY);
    if (!raw) return null;
    const s = JSON.parse(raw) as Partial<Session>;
    return typeof s.username === "string" && typeof s.password === "string" ? { username: s.username, password: s.password } : null;
  } catch {
    return null;
  }
}

export function saveSession(s: Session): void {
  try {
    sessionStorage.setItem(SESSION_KEY, JSON.stringify(s));
  } catch {
    // Sem armazenamento: o login só não sobrevive a um recarregamento
  }
}

export function clearSession(): void {
  try {
    sessionStorage.removeItem(SESSION_KEY);
  } catch {
    // nada a limpar
  }
}
