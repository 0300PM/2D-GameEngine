import { store, type EditorApi } from "@b2d/editor-core";
import ConsolePanel from "./ConsolePanel.vue";

export const consolePlugin = {
  id: "b2d.panel-console",
  name: "Konsola",
  version: "1.0.0",

  author: "B2D",
  category: "system" as const,
  tags: ["console", "logs"],
  description: "Logi edytora i silnika z filtrowaniem poziomów.",
  panels: [{ id: "console", title: "Konsola", slot: "bottom" as const, order: 10, component: ConsolePanel }],
  commands: [
    {
      id: "console.clear",
      title: "Wyczyść konsolę",
      category: "Konsola",
      shortcut: "Ctrl+L",
      run: () => store.clearConsole()
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Konsola aktywna", "info");
  }
};

export { ConsolePanel };
