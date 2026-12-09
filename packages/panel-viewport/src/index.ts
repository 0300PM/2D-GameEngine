import { store, type EditorApi } from "@b2d/editor-core";
import ViewportPanel from "./ViewportPanel.vue";

export const viewportPlugin = {
  id: "b2d.panel-viewport",
  name: "Widok sceny",
  version: "1.0.0",
  description: "Interaktywny podgląd sceny 2D z siatką, przyciąganiem i narzędziami transformacji.",
  panels: [{ id: "viewport", title: "Scena", slot: "center" as const, order: 10, component: ViewportPanel }],
  commands: [
    {
      id: "viewport.tool.select",
      title: "Narzędzie: zaznacz",
      category: "Widok",
      shortcut: "Q",
      run: () => {
        store.state.transformTool = "select";
      }
    },
    {
      id: "viewport.tool.move",
      title: "Narzędzie: przesuń",
      category: "Widok",
      shortcut: "W",
      run: () => {
        store.state.transformTool = "move";
      }
    },
    {
      id: "viewport.toggleGrid",
      title: "Przełącz siatkę",
      category: "Widok",
      shortcut: "G",
      run: () => {
        store.state.gridVisible = !store.state.gridVisible;
      }
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Widok sceny gotowy", "info");
  }
};

export { ViewportPanel };
