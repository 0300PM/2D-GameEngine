import { store, type EditorApi } from "@b2d/editor-core";
import PluginsPanel from "./PluginsPanel.vue";

export const pluginsPanelPlugin = {
  id: "b2d.panel-plugins",
  name: "Pluginy",
  version: "1.0.0",

  author: "B2D",
  category: "integration" as const,
  tags: ["plugins", "marketplace", "extensions"],
  description: "Menedżer pluginów: manifest, uprawnienia, zależności i włączanie modułów.",
  panels: [{ id: "plugins", title: "Marketplace", slot: "center" as const, order: 50, component: PluginsPanel }],
  commands: [
    {
      id: "plugins.info",
      title: "Pokaż zainstalowane pluginy",
      category: "Pluginy",
      run: () => store.log("info", `Aktywne pluginy: ${store.state.scripts.length} skryptów, ${store.state.assets.length} assetów`)
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Menedżer pluginów aktywny", "info");
  }
};

export { PluginsPanel };
