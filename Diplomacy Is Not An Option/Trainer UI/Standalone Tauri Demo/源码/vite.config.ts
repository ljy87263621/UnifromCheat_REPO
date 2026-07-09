import { defineConfig } from "vite";
import vue from "@vitejs/plugin-vue";

export default defineConfig({
  plugins: [vue()],
  clearScreen: false,
  server: {
    strictPort: false,
  },
  build: {
    outDir: "../构建产物/web",
    emptyOutDir: true,
  },
});
