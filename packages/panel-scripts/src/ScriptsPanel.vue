<script setup lang="ts">
import { computed, ref, watch } from "vue";
import {
  LANGUAGE_SPECS,
  analyzeScript,
  createScriptAsset,
  languageLabel,
  stateColor,
  store,
  type ScriptLanguage
} from "@b2d/editor-core";

const languages = Object.values(LANGUAGE_SPECS);
const query = ref("");
const filterLanguage = ref<ScriptLanguage | "all">("all");
const showApi = ref(false);
const editor = ref<HTMLTextAreaElement | null>(null);
const gutter = ref<HTMLElement | null>(null);

const scripts = computed(() => {
  const needle = query.value.trim().toLowerCase();
  return store.state.scripts.filter((script) => {
    const matchesQuery = needle.length === 0 || script.name.toLowerCase().includes(needle) || script.filePath.toLowerCase().includes(needle);
    const matchesLanguage = filterLanguage.value === "all" || script.language === filterLanguage.value;
    return matchesQuery && matchesLanguage;
  });
});

const active = computed(() => store.state.scripts.find((script) => script.id === store.state.activeScriptId) ?? null);
const diagnostics = computed(() => (active.value ? store.state.scriptDiagnostics[active.value.id] ?? [] : []));
const spec = computed(() => (active.value ? LANGUAGE_SPECS[active.value.language] : null));
const lineNumbers = computed(() => {
  const count = (active.value?.source.split("\n").length ?? 1);
  return Array.from({ length: count }, (_value, index) => index + 1);
});

const errorCount = computed(() => diagnostics.value.filter((diagnostic) => diagnostic.severity === "error").length);
const warningCount = computed(() => diagnostics.value.filter((diagnostic) => diagnostic.severity === "warning").length);

watch(
  () => active.value?.id,
  () => {
    if (active.value) validate();
  }
);

function create(language: ScriptLanguage): void {
  const count = store.state.scripts.filter((script) => script.language === language).length + 1;
  const prefix = language === "csharp" ? "PlayerController" : language === "lua" ? "player_controller" : language === "native" ? "PlayerController" : "PlayerGraph";
  const asset = createScriptAsset(`${prefix}${count}`, language, null);
  store.addScript(asset);
  validate();
}

function remove(): void {
  if (!active.value) return;
  store.removeScript(active.value.id);
}

function validate(): void {
  const script = active.value;
  if (!script) return;
  const result = analyzeScript(script);
  store.setDiagnostics(script.id, result);
}

function onSourceInput(event: Event): void {
  const script = active.value;
  if (!script) return;
  script.source = (event.target as HTMLTextAreaElement).value;
  validate();
}

function onScroll(): void {
  if (gutter.value && editor.value) gutter.value.scrollTop = editor.value.scrollTop;
}

function toggleBreakpoint(line: number): void {
  const script = active.value;
  if (!script) return;
  script.breakpoints = script.breakpoints.includes(line)
    ? script.breakpoints.filter((entry) => entry !== line)
    : [...script.breakpoints, line].sort((left, right) => left - right);
}

function setLanguage(language: ScriptLanguage): void {
  const script = active.value;
  if (!script) return;
  const template = LANGUAGE_SPECS[language].template(script.name);
  store.setScriptLanguage(script.id, language, template);
  validate();
}

function run(): void {
  const script = active.value;
  if (!script) return;
  validate();
  const errors = (store.state.scriptDiagnostics[script.id] ?? []).filter((diagnostic) => diagnostic.severity === "error");
  if (errors.length > 0) {
    script.state = "failed";
    store.log("error", `${script.name}: ${errors.length} błąd(y) — ${errors[0].message}`);
    return;
  }
  script.state = "running";
  script.ticks += 1;
  store.log("success", `${script.name} uruchomiony (${languageLabel(script.language)})`);
}

function addField(): void {
  const script = active.value;
  if (!script) return;
  const name = window.prompt("Nazwa pola (widocznego w inspektorze)", "speed");
  if (!name || name.trim().length === 0) return;
  script.fields.push({ name: name.trim(), type: "number", value: "1" });
}

function goto(line: number): void {
  const area = editor.value;
  if (!area) return;
  const lines = area.value.split("\n");
  const offset = lines.slice(0, line - 1).join("\n").length;
  area.focus();
  area.setSelectionRange(offset, offset + (lines[line - 1]?.length ?? 0));
}
</script>

<template>
  <div class="scripts-root">
    <div class="tabs">
      <button v-for="language in languages" :key="language.id" class="btn" @click="create(language.id)">
        + {{ language.label }}
      </button>
      <span class="spacer" />
      <span class="badge">{{ store.state.scripts.length }} skryptów</span>
      <button class="btn" :aria-pressed="showApi" @click="showApi = !showApi">API</button>
    </div>
    <div class="scripts-body">
      <aside class="scripts-list">
        <input v-model="query" class="input" type="search" placeholder="Szukaj skryptu…" />
        <div class="row">
          <button class="btn btn-sm" :aria-pressed="filterLanguage === 'all'" @click="filterLanguage = 'all'">Wszystkie</button>
          <button
            v-for="language in languages"
            :key="language.id"
            class="btn btn-sm"
            :aria-pressed="filterLanguage === language.id"
            @click="filterLanguage = language.id"
          >
            {{ language.label }}
          </button>
        </div>
        <p v-if="scripts.length === 0" class="empty">Brak skryptów — dodaj Lua, C# lub C++</p>
        <button
          v-for="script in scripts"
          :key="script.id"
          class="script-item"
          :aria-selected="active?.id === script.id"
          @click="store.state.activeScriptId = script.id"
        >
          <span class="state-dot" :style="{ background: stateColor(script.state) }" />
          <span class="script-meta">
            <span class="label">{{ script.name }}</span>
            <span class="script-path">{{ script.filePath }}</span>
          </span>
          <span class="badge">{{ languageLabel(script.language) }}</span>
        </button>
      </aside>

      <section v-if="active" class="script-editor">
        <header class="editor-head">
          <input class="input editor-name" :value="active.name" @change="active.name = ($event.target as HTMLInputElement).value" />
          <select class="input editor-lang" :value="active.language" @change="setLanguage(($event.target as HTMLSelectElement).value as ScriptLanguage)">
            <option v-for="language in languages" :key="language.id" :value="language.id">{{ language.label }}</option>
          </select>
          <button class="btn" @click="run">Uruchom</button>
          <button class="btn" @click="validate">Sprawdź</button>
          <button class="btn" @click="remove">Usuń</button>
          <span class="spacer" />
          <span class="badge" :data-error="errorCount > 0">{{ errorCount }} błędów</span>
          <span class="badge">{{ warningCount }} ostrzeżeń</span>
        </header>
        <div class="editor-area">
          <div ref="gutter" class="editor-gutter">
            <button
              v-for="line in lineNumbers"
              :key="line"
              class="gutter-line"
              :data-breakpoint="active.breakpoints.includes(line)"
              @click="toggleBreakpoint(line)"
            >
              {{ line }}
            </button>
          </div>
          <textarea
            ref="editor"
            class="editor-text"
            spellcheck="false"
            :value="active.source"
            @input="onSourceInput"
            @scroll="onScroll"
          />
        </div>
        <div class="editor-footer">
          <div class="diagnostics">
            <p v-if="diagnostics.length === 0" class="empty">Brak problemów</p>
            <button
              v-for="(diagnostic, index) in diagnostics"
              :key="index"
              class="diagnostic"
              :data-severity="diagnostic.severity"
              @click="goto(diagnostic.line)"
            >
              <span class="diagnostic-pos">{{ diagnostic.line }}:{{ diagnostic.column }}</span>
              <span>{{ diagnostic.message }}</span>
              <span class="badge">{{ diagnostic.code }}</span>
            </button>
          </div>
          <div class="editor-fields">
            <div class="row">
              <span class="field-label">Pola publiczne</span>
              <button class="btn btn-sm" @click="addField">+ Pole</button>
            </div>
            <div v-for="field in active.fields" :key="field.name" class="field-row">
              <span>{{ field.name }}</span>
              <input class="input" :value="field.value" @change="field.value = ($event.target as HTMLInputElement).value" />
            </div>
            <p v-if="active.fields.length === 0" class="empty">Brak pól</p>
          </div>
        </div>
      </section>
      <section v-else class="script-editor script-editor-empty">
        <p class="empty">Wybierz skrypt lub utwórz nowy</p>
      </section>

      <aside v-if="showApi && spec" class="script-api">
        <div class="group">
          <div class="group-head">Punkty wejścia</div>
          <div class="group-body">
            <code v-for="entry in spec.entryPoints" :key="entry" class="api-entry">{{ entry }}</code>
          </div>
        </div>
        <div class="group">
          <div class="group-head">Słowa kluczowe</div>
          <div class="group-body api-wrap">
            <code v-for="keyword in spec.keywords" :key="keyword" class="api-chip">{{ keyword }}</code>
          </div>
        </div>
        <div class="group">
          <div class="group-head">API silnika</div>
          <div class="group-body api-wrap">
            <code v-for="builtin in spec.builtins" :key="builtin" class="api-chip">{{ builtin }}</code>
          </div>
        </div>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.scripts-root { display: flex; flex-direction: column; flex: 1 1 auto; min-height: 0; }
.scripts-body { display: grid; grid-template-columns: minmax(170px, 230px) minmax(0, 1fr) auto; flex: 1 1 auto; min-height: 0; background: var(--line); gap: 1px; }
.scripts-list { display: flex; flex-direction: column; gap: 4px; padding: 8px; overflow: auto; background: var(--bg-1); }
.script-item { display: flex; align-items: center; gap: 8px; padding: 5px 7px; border: 1px solid transparent; border-radius: 5px; background: transparent; color: var(--text); font: inherit; cursor: pointer; text-align: left; }
.script-item:hover { background: var(--bg-2); }
.script-item[aria-selected="true"] { background: var(--accent-soft); border-color: rgba(75, 159, 255, 0.35); }
.state-dot { width: 7px; height: 7px; border-radius: 50%; flex: 0 0 auto; }
.script-meta { display: flex; flex-direction: column; min-width: 0; flex: 1 1 auto; }
.script-path { font-family: var(--mono); font-size: 10px; color: var(--text-mute); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.script-editor { display: flex; flex-direction: column; min-height: 0; background: var(--bg-0); }
.script-editor-empty { display: grid; place-items: center; }
.editor-head { display: flex; align-items: center; gap: 6px; padding: 6px 8px; background: var(--bg-1); border-bottom: 1px solid var(--line); flex-wrap: wrap; }
.editor-name { width: 170px; }
.editor-lang { width: 130px; }
.editor-area { display: grid; grid-template-columns: 46px minmax(0, 1fr); flex: 1 1 auto; min-height: 0; }
.editor-gutter { overflow: hidden; padding: 8px 0; background: var(--bg-1); border-right: 1px solid var(--line-soft); font-family: var(--mono); font-size: 11.5px; line-height: 1.55; }
.gutter-line { display: block; width: 100%; padding: 0 6px 0 0; text-align: right; border: none; background: transparent; color: var(--text-mute); font: inherit; cursor: pointer; position: relative; }
.gutter-line:hover { color: var(--text-dim); }
.gutter-line[data-breakpoint="true"]::before { content: ""; position: absolute; left: 5px; top: 4px; width: 6px; height: 6px; border-radius: 50%; background: var(--err); }
.editor-text { width: 100%; height: 100%; padding: 8px 10px; border: none; outline: none; resize: none; background: var(--bg-0); color: var(--text); font-family: var(--mono); font-size: 11.5px; line-height: 1.55; tab-size: 2; white-space: pre; overflow: auto; }
.editor-footer { display: grid; grid-template-columns: minmax(0, 1fr) minmax(160px, 240px); gap: 1px; background: var(--line); max-height: 130px; }
.diagnostics { overflow: auto; padding: 6px; background: var(--bg-1); display: flex; flex-direction: column; gap: 2px; }
.diagnostic { display: flex; align-items: center; gap: 8px; padding: 3px 6px; border: 1px solid transparent; border-radius: 4px; background: transparent; color: var(--text); font: inherit; font-size: 11px; cursor: pointer; text-align: left; }
.diagnostic:hover { background: var(--bg-2); }
.diagnostic[data-severity="error"] { color: var(--err); }
.diagnostic[data-severity="warning"] { color: var(--warn); }
.diagnostic[data-severity="info"] { color: var(--text-dim); }
.diagnostic-pos { font-family: var(--mono); font-size: 10.5px; opacity: 0.75; }
.editor-fields { overflow: auto; padding: 6px; background: var(--bg-1); display: flex; flex-direction: column; gap: 4px; }
.field-row { display: grid; grid-template-columns: minmax(0, 1fr) 72px; align-items: center; gap: 6px; font-size: 11px; }
.script-api { width: 230px; overflow: auto; padding: 8px; background: var(--bg-1); display: flex; flex-direction: column; gap: 6px; }
.api-entry { display: block; padding: 2px 0; font-family: var(--mono); font-size: 11px; color: var(--accent); }
.api-wrap { display: flex; flex-wrap: wrap; gap: 4px; }
.api-chip { padding: 1px 6px; border-radius: 4px; background: var(--bg-3); color: var(--text-dim); font-family: var(--mono); font-size: 10.5px; }
</style>
