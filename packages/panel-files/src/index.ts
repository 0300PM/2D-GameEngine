import { store, type EditorApi } from "@b2d/editor-core";
import FilesPanel from "./FilesPanel.vue";

export const filesPlugin = {
  id: "b2d.panel-files",
  name: "Pliki projektu",
  version: "1.0.0",

  author: "B2D",
  category: "panel" as const,
  tags: ["files", "project-browser"],
  description: "Przeglądarka plików projektu z wyszukiwaniem i operacjami.",
  panels: [{ id: "files", title: "Pliki", slot: "left" as const, order: 20, component: FilesPanel }],
  commands: [
    {
      id: "files.add",
      title: "Dodaj plik do projektu",
      category: "Projekt",
      run: () => {
        const index = store.state.files.length + 1;
        store.state.files.push({
          path: `assets/asset-${index}.png`,
          kind: "image",
          bytes: 1024 * index,
          modified: Date.now(),
          dirty: false
        });
      }
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Przeglądarka plików aktywna", "info");
  }
};

export { FilesPanel };
