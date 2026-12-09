import { store, type EditorApi } from "@b2d/editor-core";
import HierarchyPanel from "./HierarchyPanel.vue";

export const hierarchyPlugin = {
  id: "b2d.panel-hierarchy",
  name: "Hierarchia",
  version: "1.0.0",

  author: "B2D",
  category: "system" as const,
  tags: ["hierarchy", "objects", "scene-tree"],
  description: "Drzewo obiektów sceny z operacjami tworzenia, duplikacji i usuwania.",
  panels: [{ id: "hierarchy", title: "Hierarchia", slot: "left" as const, order: 10, component: HierarchyPanel }],
  commands: [
    {
      id: "hierarchy.create",
      title: "Nowy obiekt",
      category: "Hierarchia",
      shortcut: "Ctrl+N",
      run: () => store.createEntity(`Obiekt ${store.state.scene.entities.length + 1}`)
    },
    {
      id: "hierarchy.duplicate",
      title: "Duplikuj zaznaczone",
      category: "Hierarchia",
      shortcut: "Ctrl+D",
      run: () => store.duplicateSelection()
    },
    {
      id: "hierarchy.delete",
      title: "Usuń zaznaczone",
      category: "Hierarchia",
      shortcut: "Delete",
      run: () => store.deleteEntities([...store.state.selection])
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Panel hierarchii aktywny", "info");
  }
};

export { HierarchyPanel };
