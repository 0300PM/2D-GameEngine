import { store, type EditorApi } from "@b2d/editor-core";
import InspectorPanel from "./InspectorPanel.vue";

export const inspectorPlugin = {
  id: "b2d.panel-inspector",
  name: "Inspektor",
  version: "1.0.0",

  author: "B2D",
  category: "panel" as const,
  tags: ["inspector", "properties"],
  description: "Edycja właściwości zaznaczonego obiektu, komponentów i parametrów sceny.",
  panels: [{ id: "inspector", title: "Inspektor", slot: "right" as const, order: 10, component: InspectorPanel }],
  commands: [
    {
      id: "inspector.focus",
      title: "Zaznacz pierwszy obiekt",
      category: "Inspektor",
      run: () => {
        const first = store.state.scene.entities[0];
        if (first) store.select([first.id]);
      }
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Inspektor gotowy", "info");
  }
};

export { InspectorPanel };
