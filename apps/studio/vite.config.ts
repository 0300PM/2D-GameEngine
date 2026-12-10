import { createRequire } from "node:module";
import { dirname } from "node:path";
import { fileURLToPath, URL } from "node:url";
import vue from "@vitejs/plugin-vue";
import { defineConfig } from "vite";

const root = fileURLToPath(new URL("../..", import.meta.url));
const tauriApi = dirname(createRequire(import.meta.url).resolve("@tauri-apps/api/package.json"));

export default defineConfig({
  plugins: [vue()],
  clearScreen: false,
  optimizeDeps: { include: ["vue", "@tauri-apps/api/core"] },
  server: { port: 5178, strictPort: true },
  resolve: {
    alias: [
      { find: /^@b2d\/editor-shell\/theme\.css$/, replacement: `${root}/packages/editor-shell/src/theme.css` },
      { find: /^@tauri-apps\/api\/(.*)$/, replacement: `${tauriApi}/$1.js` },
      { find: "@b2d/editor-core", replacement: `${root}/packages/editor-core/src/index.ts` },
      { find: "@b2d/editor-shell", replacement: `${root}/packages/editor-shell/src/index.ts` },
      { find: "@b2d/bridge-tauri", replacement: `${root}/packages/bridge-tauri/src/index.ts` },
      { find: "@b2d/panel-hierarchy", replacement: `${root}/packages/panel-hierarchy/src/index.ts` },
      { find: "@b2d/panel-inspector", replacement: `${root}/packages/panel-inspector/src/index.ts` },
      { find: "@b2d/panel-viewport", replacement: `${root}/packages/panel-viewport/src/index.ts` },
      { find: "@b2d/panel-console", replacement: `${root}/packages/panel-console/src/index.ts` },
      { find: "@b2d/panel-files", replacement: `${root}/packages/panel-files/src/index.ts` },
      { find: "@b2d/panel-graph", replacement: `${root}/packages/panel-graph/src/index.ts` },
      { find: "@b2d/panel-materials", replacement: `${root}/packages/panel-materials/src/index.ts` },
      { find: "@b2d/panel-scripts", replacement: `${root}/packages/panel-scripts/src/index.ts` },
      { find: "@b2d/panel-plugins", replacement: `${root}/packages/panel-plugins/src/index.ts` }
    ]
  },
  build: { target: "es2022", outDir: "dist", emptyOutDir: true }
});
