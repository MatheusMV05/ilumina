# Ilumina Hub

Painel estático (React + Vite) publicado na Vercel. O navegador fala MQTT sobre WebSocket
seguro direto com o HiveMQ Cloud, o mesmo broker dos postes.

## Rodar

```bash
npm ci
cp .env.example .env.local   # preencha VITE_MQTT_URL
npm run dev                  # ?demo na URL usa dados simulados, sem login
npm test && npm run build
```

## Login

Usuário e senha são a credencial do painel no HiveMQ Cloud, diferente da credencial dos
postes. A senha não vai no código: fica na `sessionStorage` da aba, legível por qualquer
script da página, até sair ou fechar a aba. Quem tem essa credencial controla as luminárias.

## Deploy

1. Importe o repositório na Vercel com Root Directory `hub`.
2. Defina `VITE_MQTT_URL` como `wss://SEU-CLUSTER.s1.eu.hivemq.cloud:8884/mqtt`.
   Só o endereço: variáveis `VITE_*` são públicas, nunca coloque senha nelas.
3. Em Settings, defina `feat/hub-central` como Production Branch.
4. Faça um novo deploy depois de mudar a variável, que é lida no build.
