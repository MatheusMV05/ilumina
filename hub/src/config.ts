// Endereço do broker para o navegador (MQTT sobre WebSocket seguro). Não é segredo:
// o acesso depende do usuário e senha digitados no login.
export const MQTT_URL = (import.meta.env.VITE_MQTT_URL as string | undefined) ?? "";
