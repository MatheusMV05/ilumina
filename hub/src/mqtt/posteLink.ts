import type { MqttClient } from "mqtt";

import { encodeCommand, type Command } from "./commands";
import { topic } from "./topics";

// Conexão do painel aberto com o seu poste. O painel mostra um poste por vez; os comandos
// (exportados como funções soltas em useTelemetry) publicam por aqui.
let active: { client: MqttClient; id: string } | null = null;

export function bindPoste(client: MqttClient, id: string): void {
  active = { client, id };
}

export function unbindPoste(client: MqttClient): void {
  if (active?.client === client) active = null;
}

// Sem conexão, o comando é descartado: o selo de link já mostra que o poste está fora
export function sendCommand(command: Command): void {
  if (!active || !active.client.connected) return;
  active.client.publish(topic(active.id, "cmd"), encodeCommand(command), { qos: 1 });
}
