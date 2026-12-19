import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";

// "npm run dev" shows the page on :5173 and sends /api to the local server on :3000
export default defineConfig({
  plugins: [react()],
  server: { proxy: { "/api": "http://localhost:3000" } },
});
