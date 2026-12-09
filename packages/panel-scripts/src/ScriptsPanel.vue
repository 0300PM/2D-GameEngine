<script setup lang="ts">
import { computed, nextTick, ref } from "vue";
import {
  LANGUAGE_SPECS,
  analyzeScript,
  createScriptAsset,
  languageLabel,
  stateColor,
  store,
  type ScriptAsset,
  type ScriptLanguage
} from "@b2d/editor-core";

interface TreeFolder {
  path: string;
  label: string;
  depth: number;
  scripts: ScriptAsset[];
  children: TreeFolder[];
}

interface ContextMenuState {
  x: number;
  y: number;
  scriptId: string | null;
  folder: string | null;
}

const languages = Object.values(LANGUAGE_SPECS);
const query = ref("");
const filterLanguage = ref<ScriptLanguage | "all">("all");
const showApi = ref(false);
const editor = ref<HTMLTextAreaElement | null>(null);
const renameInput = ref<HTMLInputElement | HTMLInputElement[] | null>(null);
const expanded = ref<string[]>([""]);
const menu = ref<ContextMenuState | null>(null);
const renaming = ref<{ kind: "script" | "folder"; id: string; value: string } | null>(null);
const dialog = ref<{ kind: "script" | "folder"; language: ScriptLanguage; name: string; folder: string; error: string } | null>(null);
const dragScript = ref<string | null>(null);

const scripts = computed(() => {
  const needle = query.value.trim().toLowerCase();
  return store.state.scripts.filter((script) => {
    const matchesQuery = needle.length === 0 || script.name.toLowerCase().includes(needle) || script.filePath.toLowerCase().includes(needle);
    const matchesLanguage = filterLanguage.value === "all" || script.language === filterLanguage.value;
    return matchesQuery && matchesLanguage;
  });
});

const tree = computed<TreeFolder>(() => {
  const root: TreeFolder = { path: "", label: "Skrypty", depth: 0, scripts: [], children: [] };
  const folders = new Map<string, TreeFolder>([["", root]]);

  const ensure = (path: string): TreeFolder => {
    const existing = folders.get(path);
    if (existing) return existing;
    const parts = path.split("/");
    const parent = ensure(parts.slice(0, -1).join("/"));
    const folder: TreeFolder = { path, label: parts[parts.length - 1], depth: parent.depth + 1, scripts: [], children: [] };
    parent.children.push(folder);
    folders.set(path, folder);
    return folder;
  };

  for (const folder of store.state.scriptFolders) if (folder.length > 0) ensure(folder);
  for (const script of scripts.value) ensure(script.folder ?? "").scripts.push(script);
  return root;
});

const active = computed(() => store.state.scripts.find((script) => script.id === store.state.activeScriptId) ?? null);
const diagnostics = computed(() => (active.value ? store.state.scriptDiagnostics[active.value.id] ?? [] : []));
const spec = computed(() => (active.value ? LANGUAGE_SPECS[active.value.language] : null));
const lineNumbers = computed(() => {
  const count = active.value?.source.split("\n").length ?? 1;
  return Array.from({ length: count }, (_value, index) => index + 1);
});
const errorCount = computed(() => diagnostics.value.filter((diagnostic) => diagnostic.severity === "error").length);
const warningCount = computed(() => diagnostics.value.filter((diagnostic) => diagnostic.severity === "warning").length);

function toggleFolder(path: string): void {
  expanded.value = expanded.value.includes(path) ? expanded.value.filter((entry) => entry !== path) : [...expanded.value, path];
}

function isOpen(path: string): boolean {
  return expanded.value.includes(path);
}

function openDialog(kind: "script" | "folder", language: ScriptLanguage = "lua", folder = ""): void {
  menu.value = null;
  dialog.value = { kind, language, name: "", folder: folder || (active.value?.folder ?? ""), error: "" };
}

function confirmDialog(): void {
  const current = dialog.value;
  if (!current) return;
  const name = current.name.trim();
  if (name.length === 0) {
    current.error = "Podaj nazwę";
    return;
  }
  if (current.kind === "folder") {
    const path = current.folder ? `${current.folder}/${name}` : name;
    if (store.state.scriptFolders.includes(path)) {
      current.error = "Folder o tej nazwie już istnieje";
      return;
    }
    store.addFolder(path);
    if (!isOpen(current.folder)) expanded.value = [...expanded.value, current.folder];
    store.log("success", `Utworzono folder ${path}`);
    dialog.value = null;
    return;
  }
  const duplicate = store.state.scripts.some(
    (script) => script.name.toLowerCase() === name.toLowerCase() && (script.folder ?? "") === current.folder
  );
  if (duplicate) {
    current.error = "Skrypt o tej nazwie już istnieje w tym folderze";
    return;
  }
  const asset = createScriptAsset(name, current.language, null);
  store.addScript(asset, current.folder);
  if (current.folder && !isOpen(current.folder)) expanded.value = [...expanded.value, current.folder];
  validate();
  dialog.value = null;
}

function setLanguage(language: ScriptLanguage): void {
  const script = active.value;
  if (!script) return;
  store.setScriptLanguage(script.id, language, LANGUAGE_SPECS[language].template(script.name));
  validate();
}

function remove(script: ScriptAsset): void {
  store.removeScript(script.id);
  menu.value = null;
}

function duplicate(script: ScriptAsset): void {
  const copy = { ...createScriptAsset(`${script.name}Copy`, script.language, script.entity), source: script.source, folder: script.folder };
  store.addScript(copy, script.folder);
  menu.value = null;
}

function validate(): void {
  const script = active.value;
  if (!script) return;
  const result = analyzeScript(script);
  store.setDiagnostics(script.id, result);
  store.log(result.length === 0 ? "success" : "warn", `${script.name}: ${result.length} problem(ów)`);
}

function run(): void {
  const script = active.value;
  if (!script) return;
  const errors = analyzeScript(script).filter((diagnostic) => diagnostic.severity === "error");
  store.setDiagnostics(script.id, analyzeScript(script));
  if (errors.length > 0) {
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

function openMenu(event: MouseEvent, script: ScriptAsset | null, folder: string | null): void {
  event.preventDefault();
  event.stopPropagation();
  menu.value = {
    x: Math.min(event.clientX, window.innerWidth - 210),
    y: Math.min(event.clientY, window.innerHeight - 300),
    scriptId: script?.id ?? null,
    folder
  };
}

async function startRename(kind: "script" | "folder", id: string, value: string): Promise<void> {
  menu.value = null;
  renaming.value = { kind, id, value };
  await nextTick();
  const input = Array.isArray(renameInput.value) ? renameInput.value[0] : renameInput.value;
  input?.focus();
  input?.select();
}

function commitRename(): void {
  const current = renaming.value;
  if (!current) return;
  const value = current.value.trim();
  if (value.length > 0) {
    if (current.kind === "script") store.renameScript(current.id, value);
    else store.renameFolder(current.id, value);
  }
  renaming.value = null;
}

function onDropOnFolder(event: DragEvent, folder: string): void {
  const id = dragScript.value ?? event.dataTransfer?.getData("text/b2d-script");
  if (!id) return;
  store.moveScript(id, folder);
  dragScript.value = null;
}

function onDragStart(event: DragEvent, script: ScriptAsset): void {
  dragScript.value = script.id;
  event.dataTransfer?.setData("text/b2d-script", script.id);
}

function closeMenu(): void {
  menu.value = null;
}

function copyPath(script: ScriptAsset): void {
  void navigator.clipboard?.writeText(script.filePath);
  store.log("info", `Skopiowano ścieżkę ${script.filePath}`);
  menu.value = null;
}

function revealInFiles(script: ScriptAsset): void {
  store.log("info", `Plik ${script.filePath} jest widoczny w panelu Pliki`);
  menu.value = null;
}

function exportScript(script: ScriptAsset): void {
  const blob = new Blob([script.source], { type: "text/plain" });
  const url = URL.createObjectURL(blob);
  const link = document.createElement("a");
  link.href = url;
  link.download = script.filePath.split("/").pop() ?? `${script.name}.txt`;
  link.click();
  URL.revokeObjectURL(url);
  menu.value = null;
}
</script>

<template>
  <div class="scripts-root" @click="closeMenu" @contextmenu="closeMenu">
    <div class="tabs">
      <button class="btn" @click.stop="openDialog('script', 'lua')">+ Skrypt</button>
      <button class="btn" @click.stop="openDialog('folder')">+ Folder</button>
      <span class="spacer" />
      <span class="badge">{{ store.state.scripts.length }} skryptów</span>
      <button class="btn" :aria-pressed="showApi" @click.stop="showApi = !showApi">API</button>
    </div>

    <div class="scripts-body">
      <aside class="scripts-list" @contextmenu.prevent="openMenu($event, null, null)">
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
        <p v-if="store.state.scripts.length === 0" class="empty">Brak skryptów — kliknij prawym i utwórz pierwszy</p>
        <div class="script-tree">
          <div class="tree-row" data-root="true" @click="toggleFolder('')">
            <span class="tree-caret">{{ isOpen('') ? "▾" : "▸" }}</span>
            <span class="label">Skrypty</span>
            <span class="tree-count">{{ tree.scripts.length + tree.children.length }}</span>
          </div>
          <template v-if="isOpen('')">
            <template v-for="folder in tree.children" :key="folder.path">
              <div
                class="tree-row"
                @click="toggleFolder(folder.path)"
                @contextmenu.prevent="openMenu($event, null, folder.path)"
                @dragover.prevent
                @drop.prevent="onDropOnFolder($event, folder.path)"
              >
                <span class="tree-caret">{{ isOpen(folder.path) ? "▾" : "▸" }}</span>
                <span class="tree-icon">▤</span>
                <input
                  v-if="renaming?.kind === 'folder' && renaming.id === folder.path"
                  ref="renameInput"
                  v-model="renaming.value"
                  class="input input-inline"
                  @click.stop
                  @keydown.enter="commitRename"
                  @keydown.esc="renaming = null"
                  @blur="commitRename"
                />
                <span v-else class="label">{{ folder.label }}</span>
                <span class="tree-count">{{ folder.scripts.length }}</span>
              </div>
              <template v-if="isOpen(folder.path)">
                <button
                  v-for="script in folder.scripts"
                  :key="script.id"
                  class="script-item"
                  :aria-selected="active?.id === script.id"
                  draggable="true"
                  :style="{ paddingLeft: `${12 + folder.depth * 12}px` }"
                  @dragstart="onDragStart($event, script)"
                  @click.stop="store.state.activeScriptId = script.id"
                  @dblclick.stop="startRename('script', script.id, script.name)"
                  @contextmenu.prevent="openMenu($event, script, folder.path)"
                >
                  <span class="state-dot" :style="{ background: stateColor(script.state) }" />
                  <input
                    v-if="renaming?.kind === 'script' && renaming.id === script.id"
                    ref="renameInput"
                    v-model="renaming.value"
                    class="input input-inline"
                    @click.stop
                    @keydown.enter="commitRename"
                    @keydown.esc="renaming = null"
                    @blur="commitRename"
                  />
                  <span v-else class="script-meta">
                    <span class="label">{{ script.name }}</span>
                    <span class="script-path">{{ script.filePath }}</span>
                  </span>
                  <span class="badge">{{ languageLabel(script.language) }}</span>
                </button>
                <p v-if="folder.scripts.length === 0" class="tree-empty" :style="{ paddingLeft: `${18 + folder.depth * 12}px` }">pusty</p>
              </template>
            </template>
            <button
              v-for="script in tree.scripts"
              :key="script.id"
              class="script-item"
              :aria-selected="active?.id === script.id"
              draggable="true"
              @dragstart="onDragStart($event, script)"
              @click.stop="store.state.activeScriptId = script.id"
              @dblclick.stop="startRename('script', script.id, script.name)"
              @contextmenu.prevent="openMenu($event, script, null)"
            >
              <span class="state-dot" :style="{ background: stateColor(script.state) }" />
              <input
                v-if="renaming?.kind === 'script' && renaming.id === script.id"
                ref="renameInput"
                v-model="renaming.value"
                class="input input-inline"
                @click.stop
                @keydown.enter="commitRename"
                @keydown.esc="renaming = null"
                @blur="commitRename"
              />
              <span v-else class="script-meta">
                <span class="label">{{ script.name }}</span>
                <span class="script-path">{{ script.filePath }}</span>
              </span>
              <span class="badge">{{ languageLabel(script.language) }}</span>
            </button>
          </template>
        </div>
      </aside>

      <section v-if="active" class="script-editor">
        <header class="editor-head">
          <input class="input editor-name" :value="active.name" @change="store.renameScript(active.id, ($event.target as HTMLInputElement).value)" />
          <select class="input editor-lang" :value="active.language" @change="setLanguage(($event.target as HTMLSelectElement).value as ScriptLanguage)">
            <option v-for="language in languages" :key="language.id" :value="language.id">{{ language.label }}</option>
          </select>
          <button class="btn" @click="run">Uruchom</button>
          <button class="btn" @click="validate">Sprawdź</button>
          <button class="btn" @click="remove(active)">Usuń</button>
          <span class="spacer" />
          <span class="badge" :data-error="errorCount > 0">{{ errorCount }} błędów</span>
          <span class="badge">{{ warningCount }} ostrzeżeń</span>
        </header>
        <div class="editor-area">
          <div class="editor-gutter">
            <button
              v-for="line in lineNumbers"
              :key="line"
              class="gutter-line"
              :data-breakpoint="active.breakpoints.includes(line)"
              @click="active.breakpoints = active.breakpoints.includes(line) ? active.breakpoints.filter((entry) => entry !== line) : [...active.breakpoints, line]"
            >
              {{ line }}
            </button>
          </div>
          <textarea
            ref="editor"
            class="editor-text"
            spellcheck="false"
            :value="active.source"
            @input="store.updateScript(active.id, (script) => { script.source = ($event.target as HTMLTextAreaElement).value; })"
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
        <p class="empty">Kliknij prawym przyciskiem, aby utworzyć skrypt lub folder</p>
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

    <ul v-if="menu" class="context-menu" :style="{ left: `${menu.x}px`, top: `${menu.y}px` }" @click.stop>
      <template v-if="menu.scriptId">
        <li><button class="context-entry" @click="store.state.activeScriptId = menu.scriptId; menu = null">Otwórz</button></li>
        <li>
          <button
            class="context-entry"
            @click="startRename('script', menu.scriptId!, store.state.scripts.find((entry) => entry.id === menu!.scriptId)!.name)"
          >
            Zmień nazwę…
          </button>
        </li>
        <li><button class="context-entry" @click="duplicate(store.state.scripts.find((entry) => entry.id === menu!.scriptId)!)">Duplikuj</button></li>
        <li class="context-separator" />
        <li><button class="context-entry" @click="copyPath(store.state.scripts.find((entry) => entry.id === menu!.scriptId)!)">Kopiuj ścieżkę</button></li>
        <li><button class="context-entry" @click="exportScript(store.state.scripts.find((entry) => entry.id === menu!.scriptId)!)">Eksportuj plik</button></li>
        <li><button class="context-entry" @click="revealInFiles(store.state.scripts.find((entry) => entry.id === menu!.scriptId)!)">Pokaż w plikach</button></li>
        <li class="context-separator" />
        <li><button class="context-entry danger" @click="remove(store.state.scripts.find((entry) => entry.id === menu!.scriptId)!)">Usuń</button></li>
      </template>
      <template v-else>
        <li><button class="context-entry" @click="openDialog('script', 'lua', menu.folder ?? '')">Nowy skrypt…</button></li>
        <li><button class="context-entry" @click="openDialog('script', 'csharp', menu.folder ?? '')">Nowy skrypt C#…</button></li>
        <li><button class="context-entry" @click="openDialog('script', 'native', menu.folder ?? '')">Nowy skrypt C++…</button></li>
        <li class="context-separator" />
        <li><button class="context-entry" @click="openDialog('folder', 'lua', menu.folder ?? '')">Nowy folder…</button></li>
        <template v-if="menu.folder">
          <li class="context-separator" />
          <li><button class="context-entry" @click="startRename('folder', menu.folder!, menu.folder!.split('/').pop()!)">Zmień nazwę folderu…</button></li>
          <li><button class="context-entry danger" @click="store.removeFolder(menu.folder!); menu = null">Usuń folder</button></li>
        </template>
      </template>
    </ul>

    <div v-if="dialog" class="dialog-backdrop" @click.self="dialog = null">
      <form class="dialog" @submit.prevent="confirmDialog">
        <h3 class="dialog-title">{{ dialog.kind === "folder" ? "Nowy folder" : "Nowy skrypt" }}</h3>
        <label class="field">
          <span class="field-label">Nazwa</span>
          <input v-model="dialog.name" class="input" autofocus placeholder="np. player_controller" />
        </label>
        <label v-if="dialog.kind === 'script'" class="field">
          <span class="field-label">Język</span>
          <select v-model="dialog.language" class="input">
            <option v-for="language in languages" :key="language.id" :value="language.id">{{ language.label }}</option>
          </select>
        </label>
        <label class="field">
          <span class="field-label">Folder</span>
          <select v-model="dialog.folder" class="input">
            <option value="">(katalog główny)</option>
            <option v-for="folder in store.state.scriptFolders" :key="folder" :value="folder">{{ folder }}</option>
          </select>
        </label>
        <p v-if="dialog.error" class="dialog-error">{{ dialog.error }}</p>
        <div class="dialog-actions">
          <button type="button" class="btn" @click="dialog = null">Anuluj</button>
          <button type="submit" class="btn" :disabled="dialog.name.trim().length === 0">Utwórz</button>
        </div>
      </form>
    </div>
  </div>
</template>

<style scoped>
.scripts-root { display: flex; flex-direction: column; flex: 1 1 auto; min-height: 0; position: relative; }
.scripts-body { display: grid; grid-template-columns: minmax(190px, 250px) minmax(0, 1fr) auto; flex: 1 1 auto; min-height: 0; background: var(--line); gap: 1px; }
.scripts-list { display: flex; flex-direction: column; gap: 4px; padding: 8px; overflow: auto; background: var(--bg-1); }
.script-tree { display: flex; flex-direction: column; gap: 1px; }
.tree-row { display: flex; align-items: center; gap: 6px; height: 24px; padding: 0 6px; border-radius: 4px; color: var(--text-dim); font-size: 11px; font-weight: 600; cursor: pointer; user-select: none; }
.tree-row:hover { background: var(--bg-2); }
.tree-row[data-root="true"] { color: var(--text); }
.tree-caret { width: 9px; color: var(--text-mute); font-size: 9px; }
.tree-icon { color: var(--accent); font-size: 9px; }
.tree-count { margin-left: auto; padding: 0 5px; border-radius: 8px; background: var(--bg-3); color: var(--text-mute); font-size: 9.5px; font-weight: 500; }
.tree-empty { margin: 0; padding: 2px 0 4px; color: var(--text-mute); font-size: 10.5px; font-style: italic; }
.script-item { display: flex; align-items: center; gap: 7px; height: 30px; padding: 0 7px; border: 1px solid transparent; border-radius: 4px; background: transparent; color: var(--text); font: inherit; cursor: pointer; text-align: left; }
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
.diagnostic-pos { font-family: var(--mono); font-size: 10.5px; opacity: 0.75; }
.editor-fields { overflow: auto; padding: 6px; background: var(--bg-1); display: flex; flex-direction: column; gap: 4px; }
.field-row { display: grid; grid-template-columns: minmax(0, 1fr) 72px; align-items: center; gap: 6px; font-size: 11px; }
.script-api { width: 230px; overflow: auto; padding: 8px; background: var(--bg-1); display: flex; flex-direction: column; gap: 6px; }
.api-entry { display: block; padding: 2px 0; font-family: var(--mono); font-size: 11px; color: var(--accent); }
.api-wrap { display: flex; flex-wrap: wrap; gap: 4px; }
.api-chip { padding: 1px 6px; border-radius: 4px; background: var(--bg-3); color: var(--text-dim); font-family: var(--mono); font-size: 10.5px; }

.context-menu { position: fixed; z-index: 80; min-width: 196px; margin: 0; padding: 4px; list-style: none; background: var(--bg-2); border: 1px solid var(--line); border-radius: 6px; box-shadow: 0 18px 44px rgba(0, 0, 0, 0.6); }
.context-entry { display: block; width: 100%; height: 26px; padding: 0 10px; border: none; border-radius: 4px; background: transparent; color: var(--text); font: inherit; font-size: 11.5px; text-align: left; cursor: pointer; }
.context-entry:hover { background: var(--accent-soft); color: #cfe4ff; }
.context-entry.danger { color: var(--err); }
.context-separator { height: 1px; margin: 4px 6px; background: var(--line-soft); }

.dialog-backdrop { position: fixed; inset: 0; z-index: 90; display: grid; place-items: center; background: rgba(5, 8, 12, 0.6); }
.dialog { width: min(380px, 92vw); display: flex; flex-direction: column; gap: 10px; padding: 16px; background: var(--bg-1); border: 1px solid var(--line); border-radius: 8px; box-shadow: 0 24px 60px rgba(0, 0, 0, 0.6); }
.dialog-title { margin: 0; font-size: 13px; font-weight: 600; }
.dialog-error { margin: 0; color: var(--err); font-size: 11px; }
.dialog-actions { display: flex; justify-content: flex-end; gap: 6px; margin-top: 4px; }
</style>
