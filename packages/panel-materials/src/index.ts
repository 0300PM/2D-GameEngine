import { store, type EditorApi } from "@b2d/editor-core";
import MaterialsPanel from "./MaterialsPanel.vue";

export const materialsPlugin = {
  id: "b2d.panel-materials",
  name: "Materiały",
  version: "1.0.0",
  description: "Biblioteka materiałów, podgląd i edycja parametrów shaderów.",
  panels: [{ id: "materials", title: "Materiały", slot: "center" as const, order: 30, component: MaterialsPanel }],
  commands: [
    {
      id: "materials.create",
      title: "Nowy materiał",
      category: "Materiały",
      run: () => {
        const name = `Material ${store.state.materials.length + 1}`;
        store.state.materials.push({ name, shader: "default", blendMode: "alpha", parameters: { roughness: 0.5 } });
        store.log("info", `Dodano materiał ${name}`);
      }
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Biblioteka materiałów aktywna", "info");
  }
};

export { MaterialsPanel };
