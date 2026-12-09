import { store, type EditorApi } from "@b2d/editor-core";
import ViewportPanel from "./ViewportPanel.vue";

export const viewportPlugin = {
  id: "b2d.panel-viewport",
  name: "Widok sceny",
  version: "1.0.0",

  author: "B2D",
  category: "panel" as const,
  tags: ["viewport", "scene", "gizmo"],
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
      id: "viewport.tool.rotate",
      title: "Narzędzie: obróć",
      category: "Widok",
      shortcut: "E",
      run: () => {
        store.state.transformTool = "rotate";
      }
    },
    {
      id: "viewport.tool.scale",
      title: "Narzędzie: skaluj",
      category: "Widok",
      shortcut: "R",
      run: () => {
        store.state.transformTool = "scale";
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
