import { store, type EditorApi } from "@b2d/editor-core";
import PluginsPanel from "./PluginsPanel.vue";

export const pluginsPanelPlugin = {
  id: "b2d.panel-plugins",
  name: "Pluginy",
  version: "1.0.0",
  description: "Menedżer pluginów: manifest, uprawnienia, zależności i włączanie modułów.",
  panels: [{ id: "plugins", title: "Pluginy", slot: "center" as const, order: 50, component: PluginsPanel }],
  commands: [
    {
      id: "plugins.info",
      title: "Pokaż zainstalowane pluginy",
      category: "Pluginy",
      run: () => store.log("info", `Aktywne pluginy: ${store.state.scripts.length} skryptów, ${store.state.materials.length} materiałów`)
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Menedżer pluginów aktywny", "info");
  }
};

export { PluginsPanel };
