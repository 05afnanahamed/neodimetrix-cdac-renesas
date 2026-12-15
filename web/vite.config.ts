import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";

// Dev: `npm run dev` proxies /api to the ARIES instance (8000). Use VITE_API_TARGET to point at the RA6E2 one (8001).
export default defineConfig({
  plugins: [react()],
  server: { port: 5173, proxy: { "/api": process.env.VITE_API_TARGET || "http://127.0.0.1:8000" } },
  build: { outDir: "dist", sourcemap: false },
});
