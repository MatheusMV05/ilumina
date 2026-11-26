import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";

// Hub publicado na Vercel: build estático; os dados chegam por MQTT direto no navegador.
export default defineConfig({
  plugins: [react()],
  build: { target: "es2020" },
});
