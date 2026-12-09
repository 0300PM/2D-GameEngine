import { createApp } from "vue";
import "@b2d/editor-shell/theme.css";
import { bridgePlugin } from "@b2d/bridge-tauri";
import { hierarchyPlugin } from "@b2d/panel-hierarchy";
import { inspectorPlugin } from "@b2d/panel-inspector";
import { viewportPlugin } from "@b2d/panel-viewport";
import { consolePlugin } from "@b2d/panel-console";
import { filesPlugin } from "@b2d/panel-files";
import { graphPlugin } from "@b2d/panel-graph";
import { materialsPlugin } from "@b2d/panel-materials";
import { scriptsPlugin } from "@b2d/panel-scripts";
import { pluginsPanelPlugin } from "@b2d/panel-plugins";
import App from "./App.vue";

const plugins = [
  hierarchyPlugin,
  viewportPlugin,
  inspectorPlugin,
  filesPlugin,
  graphPlugin,
  materialsPlugin,
  scriptsPlugin,
  pluginsPanelPlugin,
  consolePlugin,
  bridgePlugin
];

createApp(App, { plugins }).mount("#app");
