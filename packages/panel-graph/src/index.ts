import { store, type EditorApi } from "@b2d/editor-core";
import GraphPanel from "./GraphPanel.vue";

export const graphPlugin = {
  id: "b2d.panel-graph",
  name: "Edytor węzłów",
  version: "1.0.0",

  author: "B2D",
  category: "panel" as const,
  tags: ["graph", "visual-scripting", "nodes"],
  description: "Graf wizualnego skryptowania z węzłami, portami i połączeniami.",
  panels: [{ id: "graph", title: "Graf", slot: "center" as const, order: 20, component: GraphPanel }],
  commands: [
    {
      id: "graph.addNode",
      title: "Dodaj węzeł",
      category: "Graf",
      run: () => {
        const index = store.state.graph.nodes.length + 1;
        store.state.graph.nodes.push({
          id: `node-${index}`,
          type: "action",
          title: `Węzeł ${index}`,
          x: 60 + index * 30,
          y: 60 + index * 20,
          inputs: ["wejście"],
          outputs: ["wyjście"],
          properties: {}
        });
      }
    },
    {
      id: "graph.clear",
      title: "Wyczyść graf",
      category: "Graf",
      run: () => {
        store.state.graph.nodes = [];
        store.state.graph.links = [];
      }
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Edytor węzłów aktywny", "info");
  }
};

export { GraphPanel };
