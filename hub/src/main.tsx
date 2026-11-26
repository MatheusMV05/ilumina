import { StrictMode } from "react";
import { createRoot } from "react-dom/client";

import { App } from "./App";
import { Intro } from "./components/Intro";
import { Login } from "./components/Login";
import { Sky } from "./components/Sky";
import { DEMO } from "./demo";
import { MqttProvider, useMqtt } from "./mqtt/MqttProvider";
import "./styles.css";

// Sem sessão aberta mostra o login. Reconectando, mantém a tela (o selo de link avisa).
function Gate() {
  const { client } = useMqtt();
  return client ? <App /> : <Login />;
}

createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <Sky />
    {DEMO ? <App /> : <MqttProvider><Gate /></MqttProvider>}
    <Intro />
  </StrictMode>,
);
