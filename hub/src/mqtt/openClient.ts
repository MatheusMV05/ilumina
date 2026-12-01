import mqtt, { type MqttClient } from "mqtt";

// mqtt.connect lança erro na hora se o endereço for malformado (VITE_MQTT_URL errada)
export function openClient(url: string, session: { username: string; password: string }): MqttClient | null {
  try {
    return mqtt.connect(url, {
      ...session,
      clientId: `ilumina-hub-${Math.random().toString(16).slice(2, 10)}`,
      clean: true,
      reconnectPeriod: 3000,
      connectTimeout: 10000,
    });
  } catch {
    return null;
  }
}
