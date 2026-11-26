import { useState, type FormEvent } from "react";
import { LockKeyIcon, SignInIcon } from "@phosphor-icons/react";

import { useMqtt } from "../mqtt/MqttProvider";
import { Widget } from "./Widget";

// Login com a credencial do painel no HiveMQ Cloud. A senha é digitada aqui e não vai no
// código publicado; quem decide se ela vale é o próprio broker.
export function Login() {
  const { login, status, error } = useMqtt();
  const [username, setUsername] = useState("");
  const [password, setPassword] = useState("");
  const busy = status === "connecting";

  const submit = (e: FormEvent) => {
    e.preventDefault();
    if (username && password) login(username, password);
  };

  return (
    <main className="login-screen">
      <Widget color="#1f8fd6" icon={LockKeyIcon} title="Ilumina Hub" className="login-card">
        <p className="widget-note">Entre com a credencial do painel para ver e gerenciar os postes conectados.</p>
        <form className="login-form" onSubmit={submit}>
          <label>
            Usuário
            <input autoComplete="username" value={username} onChange={(e) => setUsername(e.target.value)} required />
          </label>
          <label>
            Senha
            <input type="password" autoComplete="current-password" value={password} onChange={(e) => setPassword(e.target.value)} required />
          </label>
          {error && <p className="login-error" role="alert">{error[0].toUpperCase() + error.slice(1)}.</p>}
          <button type="submit" className="btn btn-gel" disabled={busy}>
            <SignInIcon weight="bold" aria-hidden="true" /> {busy ? "Conectando..." : "Entrar"}
          </button>
        </form>
      </Widget>
    </main>
  );
}
