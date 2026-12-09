import type { ScriptAsset, ScriptDiagnostic, ScriptField, ScriptLanguage, ScriptState } from "./types";

export interface LanguageSpec {
  id: ScriptLanguage;
  label: string;
  extension: string;
  entryPoints: string[];
  keywords: string[];
  builtins: string[];
  template: (name: string) => string;
}

export const LANGUAGE_SPECS: Record<ScriptLanguage, LanguageSpec> = {
  lua: {
    id: "lua",
    label: "Lua",
    extension: "lua",
    entryPoints: ["on_load", "on_start", "on_update", "on_fixed_update", "on_render", "on_destroy"],
    keywords: [
      "function", "local", "if", "then", "else", "elseif", "end", "for", "while", "do", "return",
      "break", "and", "or", "not", "nil", "true", "false", "repeat", "until"
    ],
    builtins: ["log", "time", "deltaTime", "vec2", "clamp", "lerp", "distance", "random", "entity"],
    template: (name) => `-- ${name}
local speed = 120

function on_start(self)
  log("start: " .. self.name)
end

function on_update(self, dt)
  self.position.x = self.position.x + speed * dt
end

function on_destroy(self)
  log("destroy: " .. self.name)
end
`
  },
  csharp: {
    id: "csharp",
    label: "C#",
    extension: "cs",
    entryPoints: ["OnLoad", "OnStart", "OnUpdate", "OnFixedUpdate", "OnRender", "OnDestroy", "OnTriggerEnter"],
    keywords: [
      "using", "namespace", "class", "public", "private", "protected", "internal", "static", "void",
      "float", "double", "int", "bool", "string", "var", "new", "return", "if", "else", "for",
      "foreach", "while", "switch", "case", "break", "override", "virtual", "readonly", "this"
    ],
    builtins: ["Log", "Time", "DeltaTime", "Vector2", "Mathf", "Entity", "Transform", "Input"],
    template: (name) => `using B2D;

public class ${name} : ScriptBehaviour
{
    public float Speed = 120f;

    public override void OnStart()
    {
        Log($"start: {Entity.Name}");
    }

    public override void OnUpdate(float deltaTime)
    {
        Transform.Position.X += Speed * deltaTime;
    }

    public override void OnDestroy()
    {
        Log($"destroy: {Entity.Name}");
    }
}
`
  },
  native: {
    id: "native",
    label: "C++ (natywny)",
    extension: "cpp",
    entryPoints: ["onLoad", "onStart", "onUpdate", "onFixedUpdate", "onRender", "onDestroy"],
    keywords: [
      "auto", "class", "struct", "const", "constexpr", "namespace", "public", "private", "void",
      "float", "double", "int", "bool", "return", "if", "else", "for", "while", "template", "using"
    ],
    builtins: ["b2d::log", "b2d::ScriptValue", "b2d::ScriptContext", "b2d::Vec2", "b2d::clamp"],
    template: (name) => `#include "b2d/script/script_system.hpp"

namespace {
struct ${name} {
  void onStart(b2d::ScriptContext& context) {
    context.print("start: " + context.entity);
  }

  void onUpdate(b2d::ScriptContext& context, const b2d::ScriptArgs&) {
    const b2d::Scalar dt = static_cast<b2d::Scalar>(context.deltaTime);
    (void)dt;
  }
};
}
`
  },
  visual: {
    id: "visual",
    label: "Graf wizualny",
    extension: "graph.json",
    entryPoints: ["OnStart", "OnUpdate", "OnEvent"],
    keywords: ["event", "action", "branch", "loop", "value", "call"],
    builtins: ["OnStart", "OnUpdate", "OnEvent", "MoveBy", "SetPosition", "PlayAnimation", "Emit"],
    template: () => JSON.stringify(
      {
        nodes: [
          { id: "start", type: "event", title: "OnStart", x: 40, y: 40 },
          { id: "update", type: "event", title: "OnUpdate", x: 40, y: 160 }
        ],
        links: []
      },
      null,
      2
    )
  }
};

export const languageLabel = (language: ScriptLanguage): string => LANGUAGE_SPECS[language].label;

export function createScriptAsset(name: string, language: ScriptLanguage, entity: string | null): ScriptAsset {
  const spec = LANGUAGE_SPECS[language];
  return {
    id: `script-${Date.now()}-${Math.floor(Math.random() * 1000)}`,
    name,
    language,
    entity,
    source: spec.template(name),
    filePath: `scripts/${name}.${spec.extension}`,
    state: "loaded",
    enabled: true,
    executionOrder: 0,
    fields: [],
    error: "",
    breakpoints: [],
    folder: "",
    ticks: 0
  };
}

const luaBlockOpeners = /^(function|if|for|while|repeat)\b/;
const luaBlockClosers = /^(end|until)\b/;

export function analyzeLua(source: string): ScriptDiagnostic[] {
  const diagnostics: ScriptDiagnostic[] = [];
  const lines = source.split("\n");
  let depth = 0;
  lines.forEach((line, index) => {
    const trimmed = line.replace(/--.*$/, "").trim();
    if (trimmed.length === 0) return;
    if (luaBlockOpeners.test(trimmed)) depth += 1;
    if (trimmed.startsWith("elseif") || trimmed.startsWith("else")) depth += 0;
    if (luaBlockClosers.test(trimmed)) depth -= 1;
    if (depth < 0) {
      diagnostics.push({
        line: index + 1,
        column: 1,
        severity: "error",
        message: "Nadmiarowe `end` — blok nie został otwarty",
        code: "lua-unexpected-end"
      });
      depth = 0;
    }
    const unbalanced = (line.match(/\(/g)?.length ?? 0) - (line.match(/\)/g)?.length ?? 0);
    if (unbalanced !== 0) {
      diagnostics.push({
        line: index + 1,
        column: line.length,
        severity: "warning",
        message: "Niedomknięty nawias w linii",
        code: "lua-parens"
      });
    }
  });
  if (depth > 0) {
    diagnostics.push({
      line: lines.length,
      column: 1,
      severity: "error",
      message: `Brakuje ${depth} × \`end\``,
      code: "lua-missing-end"
    });
  }
  return diagnostics;
}

export function analyzeCSharp(source: string): ScriptDiagnostic[] {
  const diagnostics: ScriptDiagnostic[] = [];
  const lines = source.split("\n");
  let depth = 0;
  let hasClass = false;
  let hasUpdate = false;
  lines.forEach((line, index) => {
    const trimmed = line.replace(/\/\/.*$/, "").trim();
    if (/\bclass\s+\w+/.test(trimmed)) hasClass = true;
    if (/\b(OnUpdate|OnStart)\s*\(/.test(trimmed)) hasUpdate = true;
    depth += (trimmed.match(/\{/g)?.length ?? 0) - (trimmed.match(/\}/g)?.length ?? 0);
    if (depth < 0) {
      diagnostics.push({
        line: index + 1,
        column: 1,
        severity: "error",
        message: "Nadmiarowa klamra zamykająca",
        code: "cs-unexpected-brace"
      });
      depth = 0;
    }
    if (/;\s*$/.test(trimmed) === false && /^[a-zA-Z_].*[^;{}]$/.test(trimmed) && !trimmed.startsWith("using") && !trimmed.startsWith("#")) {
      if (!/[{}]$/.test(trimmed) && !/^(public|private|protected|internal|namespace|class)/.test(trimmed)) {
        diagnostics.push({
          line: index + 1,
          column: line.length,
          severity: "warning",
          message: "Prawdopodobnie brakuje średnika",
          code: "cs-missing-semicolon"
        });
      }
    }
  });
  if (!hasClass) {
    diagnostics.push({
      line: 1,
      column: 1,
      severity: "error",
      message: "Skrypt C# musi dziedziczyć po ScriptBehaviour w klasie",
      code: "cs-missing-class"
    });
  }
  if (!hasUpdate) {
    diagnostics.push({
      line: 1,
      column: 1,
      severity: "info",
      message: "Brak OnStart/OnUpdate — skrypt nie wykona logiki w pętli",
      code: "cs-no-entry"
    });
  }
  if (depth > 0) {
    diagnostics.push({
      line: lines.length,
      column: 1,
      severity: "error",
      message: `Brakuje ${depth} × \`}\``,
      code: "cs-missing-brace"
    });
  }
  return diagnostics;
}

export function analyzeNative(source: string): ScriptDiagnostic[] {
  const diagnostics: ScriptDiagnostic[] = [];
  const depth = source.split("").reduce((total, char) => {
    if (char === "{") return total + 1;
    if (char === "}") return total - 1;
    return total;
  }, 0);
  if (depth !== 0) {
    diagnostics.push({
      line: source.split("\n").length,
      column: 1,
      severity: "error",
      message: depth > 0 ? `Brakuje ${depth} × \`}\`` : "Nadmiarowa klamra zamykająca",
      code: "cpp-braces"
    });
  }
  if (!source.includes("#include")) {
    diagnostics.push({
      line: 1,
      column: 1,
      severity: "warning",
      message: "Brak #include — moduł natywny nie skompiluje się",
      code: "cpp-no-include"
    });
  }
  return diagnostics;
}

export function analyzeScript(asset: ScriptAsset): ScriptDiagnostic[] {
  switch (asset.language) {
    case "lua":
      return analyzeLua(asset.source);
    case "csharp":
      return analyzeCSharp(asset.source);
    case "native":
      return analyzeNative(asset.source);
    case "visual":
      try {
        JSON.parse(asset.source);
        return [];
      } catch (error) {
        return [
          {
            line: 1,
            column: 1,
            severity: "error",
            message: `Niepoprawny JSON grafu: ${String(error)}`,
            code: "visual-json"
          }
        ];
      }
    default:
      return [];
  }
}

export function detectLanguage(filePath: string): ScriptLanguage | null {
  const lower = filePath.toLowerCase();
  if (lower.endsWith(".lua")) return "lua";
  if (lower.endsWith(".cs")) return "csharp";
  if (lower.endsWith(".cpp") || lower.endsWith(".hpp") || lower.endsWith(".h")) return "native";
  if (lower.endsWith(".graph.json")) return "visual";
  return null;
}

export function stateColor(state: ScriptState): string {
  switch (state) {
    case "running":
      return "#4ade80";
    case "failed":
      return "#f45b69";
    case "paused":
      return "#f5b942";
    case "disabled":
    case "unloaded":
      return "#5f6b7c";
    default:
      return "#4b9fff";
  }
}

export function makeField(name: string, type: ScriptField["type"], value: string): ScriptField {
  return { name, type, value };
}
