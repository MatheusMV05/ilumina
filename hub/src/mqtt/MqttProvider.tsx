import { createContext, useCallback, useContext, useEffect, useRef, useState, type ReactNode } from "react";
import mqtt, { type MqttClient } from "mqtt";

import { MQTT_URL } from "../config";
import { clearSession, connectErrorMessage, isAuthError, loadSession, saveSession } from "./connection";

export type MqttStatus = "idle" | "connecting" | "connected" | "error";

interface MqttContextValue {
  // Só existe enquanto a sessão está aberta; pode estar reconectando (status "connecting")
  client: MqttClient | null;
  status: MqttStatus;
  error: string | null;
  username: string | null;
  login(username: string, password: string): void;
  logout(): void;
}

const MqttContext = createContext<MqttContextValue | null>(null);

// Para quem também roda fora do provider (modo ?demo)
export function useOptionalMqtt(): MqttContextValue | null {
  return useContext(MqttContext);
}

export function useMqtt(): MqttContextValue {
  const ctx = useContext(MqttContext);
  if (!ctx) throw new Error("useMqtt fora do MqttProvider");
  return ctx;
}

const randomId = () => Math.random().toString(16).slice(2, 10);

export function MqttProvider({ children }: { children: ReactNode }) {
  const [client, setClient] = useState<MqttClient | null>(null);
  const [status, setStatus] = useState<MqttStatus>("idle");
  const [error, setError] = useState<string | null>(null);
  const [username, setUsername] = useState<string | null>(null);
  const current = useRef<MqttClient | null>(null);

  const stop = useCallback(() => {
    current.current?.end(true);
    current.current = null;
    setClient(null);
  }, []);

  const login = useCallback((user: string, password: string) => {
    stop();
    if (!MQTT_URL) {
      setStatus("error");
      setError("hub sem endereço do broker (VITE_MQTT_URL)");
      return;
    }
    setStatus("connecting");
    setError(null);
    let everConnected = false;
    const c = mqtt.connect(MQTT_URL, {
      username: user,
      password,
      clientId: `ilumina-hub-${randomId()}`,
      clean: true,
      reconnectPeriod: 3000,
      connectTimeout: 10000,
    });
    current.current = c;

    const fail = (err: unknown) => {
      if (current.current !== c) return;
      // Senha errada nunca vai passar; broker fora do ar antes do primeiro login também
      // volta para o formulário, em vez de deixar a tela carregando para sempre
      if (isAuthError(err) || !everConnected) {
        if (isAuthError(err)) clearSession();
        stop();
        setStatus("error");
        setError(connectErrorMessage(err));
      }
    };

    c.on("connect", () => {
      if (current.current !== c) return;
      everConnected = true;
      saveSession({ username: user, password });
      setUsername(user);
      setClient(c);
      setStatus("connected");
    });
    c.on("error", fail);
    c.on("close", () => {
      if (current.current !== c) return;
      if (!everConnected) fail(new Error("sem conexão"));
      else setStatus("connecting");  // o mqtt.js reconecta e reassina sozinho
    });
  }, [stop]);

  const logout = useCallback(() => {
    clearSession();
    stop();
    setUsername(null);
    setStatus("idle");
    setError(null);
  }, [stop]);

  // Aba recarregada: retoma o login guardado
  useEffect(() => {
    const saved = loadSession();
    if (saved) login(saved.username, saved.password);
    return () => {
      current.current?.end(true);
    };
  }, [login]);

  return (
    <MqttContext.Provider value={{ client, status, error, username, login, logout }}>
      {children}
    </MqttContext.Provider>
  );
}
