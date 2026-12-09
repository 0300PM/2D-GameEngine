import { createScriptAsset, store, type EditorApi, type ScriptLanguage } from "@b2d/editor-core";
import ScriptsPanel from "./ScriptsPanel.vue";

const createIn = (language: ScriptLanguage) => () => {
  const count = store.state.scripts.filter((script) => script.language === language).length + 1;
  const prefix =
    language === "csharp" ? "PlayerController" : language === "lua" ? "player_controller" : language === "native" ? "PlayerController" : "PlayerGraph";
  store.addScript(createScriptAsset(`${prefix}${count}`, language, null));
};

export const scriptsPlugin = {
  id: "b2d.panel-scripts",
  name: "Skrypty",
  version: "1.0.0",

  author: "B2D",
  category: "scripting" as const,
  tags: ["scripts", "lua", "csharp", "cpp", "folders"],
  description: "Edytor skryptów Lua, C#, C++ i grafów wizualnych z diagnostyką i punktami przerwania.",
  panels: [{ id: "scripts", title: "Skrypty", slot: "center" as const, order: 40, component: ScriptsPanel }],
  commands: [
    { id: "scripts.new.lua", title: "Nowy skrypt Lua", category: "Skrypty", run: createIn("lua") },
    { id: "scripts.new.csharp", title: "Nowy skrypt C#", category: "Skrypty", run: createIn("csharp") },
    { id: "scripts.new.native", title: "Nowy skrypt C++", category: "Skrypty", run: createIn("native") },
    { id: "scripts.new.visual", title: "Nowy graf wizualny", category: "Skrypty", run: createIn("visual") },
    {
      id: "scripts.runAll",
      title: "Uruchom wszystkie skrypty",
      category: "Skrypty",
      run: () => {
        let started = 0;
        for (const script of store.state.scripts) {
          const errors = (store.state.scriptDiagnostics[script.id] ?? []).filter((diagnostic) => diagnostic.severity === "error");
          if (errors.length === 0 && script.enabled) {
            script.state = "running";
            script.ticks += 1;
            started += 1;
          } else {
            script.state = "failed";
          }
        }
        store.log(started > 0 ? "success" : "warn", `Uruchomiono ${started} skrypt(ów)`);
      }
    }
  ],
  setup: (api: EditorApi) => {
    api.log("Edytor skryptów aktywny (Lua, C#, C++, grafy)", "info");
  }
};

export { ScriptsPanel };
