<script setup lang="ts">
import { computed, ref } from "vue";
import { store } from "@b2d/editor-core";

type PluginKind = "system" | "importer" | "panel" | "event" | "native" | "script-language";

interface LoadedPlugin {
  id: string;
  name: string;
  version: string;
  engine: string;
  author: string;
  description: string;
  permissions: string[];
  dependencies: Record<string, string>;
  kinds: PluginKind[];
  enabled: boolean;
  errors: string[];
}

const plugins = ref<LoadedPlugin[]>([
  {
    id: "b2d.csharp-scripting",
    name: "C# Scripting",
    version: "1.0.0",
    engine: "^1.0.0",
    author: "B2D",
    description: "Język skryptów C# dla komponentów ScriptBehaviour",
    permissions: ["systems", "events"],
    dependencies: {},
    kinds: ["script-language"],
    enabled: true,
    errors: []
  },
  {
    id: "b2d.lua-scripting",
    name: "Lua Scripting",
    version: "1.0.0",
    engine: "^1.0.0",
    author: "B2D",
    description: "Lekkie skrypty Lua z hot reloadem",
    permissions: ["systems"],
    dependencies: {},
    kinds: ["script-language"],
    enabled: true,
    errors: []
  },
  {
    id: "b2d.visual-scripting",
    name: "Visual Scripting",
    version: "1.0.0",
    engine: "^1.0.0",
    author: "B2D",
    description: "Grafy węzłów wykonywane przez VisualScriptRuntime",
    permissions: ["systems", "panels"],
    dependencies: {},
    kinds: ["script-language", "panel"],
    enabled: true,
    errors: []
  }
]);

const manifestText = ref("");
const manifestErrors = ref<string[]>([]);
const selected = ref<string | null>(null);

const selectedPlugin = computed(() => plugins.value.find((plugin) => plugin.id === selected.value) ?? null);
const idPattern = /^[a-z0-9][a-z0-9-]*$/;
const versionPattern = /^\d+\.\d+\.\d+$/;
const permissions = ["systems", "importers", "panels", "events", "scenes", "assets", "storage"];

function validateManifest(): void {
  manifestErrors.value = [];
  let parsed: Record<string, unknown>;
  try {
    parsed = JSON.parse(manifestText.value) as Record<string, unknown>;
  } catch (error) {
    manifestErrors.value = [`Niepoprawny JSON: ${String(error)}`];
    return;
  }
  for (const field of ["id", "version", "engine"]) {
    if (typeof parsed[field] !== "string" || (parsed[field] as string).trim() === "") {
      manifestErrors.value.push(`Pole "${field}" jest wymagane`);
    }
  }
  if (typeof parsed.id === "string" && !idPattern.test(parsed.id)) {
    manifestErrors.value.push('Identyfikator musi być kebab-case, np. "moj-plugin"');
  }
  if (typeof parsed.version === "string" && !versionPattern.test(parsed.version)) {
    manifestErrors.value.push("Wersja musi mieć format x.y.z");
  }
  if (parsed.permissions !== undefined) {
    if (!Array.isArray(parsed.permissions)) {
      manifestErrors.value.push("permissions musi być tablicą");
    } else {
      for (const permission of parsed.permissions) {
        if (typeof permission !== "string" || !permissions.includes(permission)) {
          manifestErrors.value.push(`Nieznane uprawnienie: ${String(permission)}`);
        }
      }
    }
  }
  if (manifestErrors.value.length === 0) store.log("success", `Manifest ${String(parsed.id)} jest poprawny`);
  else store.log("error", `Manifest: ${manifestErrors.value.length} problem(ów)`);
}

function install(): void {
  validateManifest();
  if (manifestErrors.value.length > 0) return;
  const parsed = JSON.parse(manifestText.value) as Record<string, unknown>;
  const id = String(parsed.id);
  if (plugins.value.some((plugin) => plugin.id === id)) {
    store.log("warn", `Plugin ${id} jest już zainstalowany`);
    return;
  }
  plugins.value.push({
    id,
    name: String(parsed.name ?? id),
    version: String(parsed.version),
    engine: String(parsed.engine),
    author: String(parsed.author ?? "—"),
    description: String(parsed.description ?? ""),
    permissions: Array.isArray(parsed.permissions) ? parsed.permissions.map(String) : [],
    dependencies: (parsed.dependencies as Record<string, string>) ?? {},
    kinds: ["system"],
    enabled: true,
    errors: []
  });
  store.log("success", `Zainstalowano plugin ${id}`);
  manifestText.value = "";
}

function toggle(plugin: LoadedPlugin): void {
  plugin.enabled = !plugin.enabled;
  store.log(plugin.enabled ? "info" : "warn", `Plugin ${plugin.id} ${plugin.enabled ? "włączony" : "wyłączony"}`);
}

function remove(plugin: LoadedPlugin): void {
  plugins.value = plugins.value.filter((entry) => entry.id !== plugin.id);
  if (selected.value === plugin.id) selected.value = null;
  store.log("warn", `Usunięto plugin ${plugin.id}`);
}

function togglePermission(plugin: LoadedPlugin, permission: string): void {
  plugin.permissions = plugin.permissions.includes(permission)
    ? plugin.permissions.filter((entry) => entry !== permission)
    : [...plugin.permissions, permission];
}
</script>

<template>
  <div class="plugins-root">
    <div class="tabs">
      <span class="badge">{{ plugins.filter((plugin) => plugin.enabled).length }} / {{ plugins.length }} aktywnych</span>
      <span class="spacer" />
      <button class="btn" @click="validateManifest">Sprawdź manifest</button>
    </div>
    <div class="plugins-body">
      <aside class="plugin-list">
        <p v-if="plugins.length === 0" class="empty">Brak pluginów</p>
        <button
          v-for="plugin in plugins"
          :key="plugin.id"
          class="plugin-item"
          :aria-selected="selected === plugin.id"
          @click="selected = plugin.id"
        >
          <span class="state-dot" :data-enabled="plugin.enabled" />
          <span class="plugin-meta">
            <span class="label">{{ plugin.name }}</span>
            <span class="plugin-id">{{ plugin.id }} · v{{ plugin.version }}</span>
          </span>
        </button>
      </aside>

      <section class="plugin-detail">
        <template v-if="selectedPlugin">
          <div class="group">
            <div class="group-head">{{ selectedPlugin.name }}</div>
            <div class="group-body">
              <p class="plugin-desc">{{ selectedPlugin.description || "Brak opisu" }}</p>
              <div class="field"><span class="field-label">Identyfikator</span><span class="value">{{ selectedPlugin.id }}</span></div>
              <div class="field"><span class="field-label">Wersja</span><span class="value">{{ selectedPlugin.version }}</span></div>
              <div class="field"><span class="field-label">Silnik</span><span class="value">{{ selectedPlugin.engine }}</span></div>
              <div class="field"><span class="field-label">Autor</span><span class="value">{{ selectedPlugin.author }}</span></div>
              <div class="field"><span class="field-label">Typ</span><span class="value">{{ selectedPlugin.kinds.join(", ") }}</span></div>
              <div class="row">
                <button class="btn" @click="toggle(selectedPlugin)">{{ selectedPlugin.enabled ? "Wyłącz" : "Włącz" }}</button>
                <button class="btn" @click="remove(selectedPlugin)">Usuń</button>
              </div>
            </div>
          </div>
          <div class="group">
            <div class="group-head">Uprawnienia</div>
            <div class="group-body">
              <label v-for="permission in permissions" :key="permission" class="check">
                <input
                  type="checkbox"
                  :checked="selectedPlugin.permissions.includes(permission)"
                  @change="togglePermission(selectedPlugin, permission)"
                />
                <span>{{ permission }}</span>
              </label>
            </div>
          </div>
        </template>

        <div class="group">
          <div class="group-head">Nowy plugin — manifest</div>
          <div class="group-body">
            <textarea
              v-model="manifestText"
              class="manifest"
              spellcheck="false"
              placeholder='{ "id": "moj-plugin", "version": "1.0.0", "engine": "^1.0.0" }'
            />
            <div class="row">
              <button class="btn" @click="install">Zainstaluj</button>
              <button class="btn" @click="manifestText = ''">Wyczyść</button>
            </div>
            <p v-if="manifestErrors.length === 0" class="empty">Brak problemów w manifeście</p>
            <p v-for="(error, index) in manifestErrors" :key="index" class="manifest-error">{{ error }}</p>
          </div>
        </div>
      </section>
    </div>
  </div>
</template>

<style scoped>
.plugins-root { display: flex; flex-direction: column; flex: 1 1 auto; min-height: 0; }
.plugins-body { display: grid; grid-template-columns: minmax(180px, 240px) minmax(0, 1fr); gap: 1px; flex: 1 1 auto; min-height: 0; background: var(--line); }
.plugin-list { display: flex; flex-direction: column; gap: 3px; padding: 8px; overflow: auto; background: var(--bg-1); }
.plugin-item { display: flex; align-items: center; gap: 8px; padding: 5px 7px; border: 1px solid transparent; border-radius: 5px; background: transparent; color: var(--text); font: inherit; cursor: pointer; text-align: left; }
.plugin-item:hover { background: var(--bg-2); }
.plugin-item[aria-selected="true"] { background: var(--accent-soft); border-color: rgba(75, 159, 255, 0.35); }
.plugin-meta { display: flex; flex-direction: column; min-width: 0; }
.plugin-id { font-family: var(--mono); font-size: 10px; color: var(--text-mute); }
.state-dot { width: 7px; height: 7px; border-radius: 50%; background: var(--text-mute); flex: 0 0 auto; }
.state-dot[data-enabled="true"] { background: var(--ok); }
.plugin-detail { display: flex; flex-direction: column; gap: 8px; padding: 10px; overflow: auto; background: var(--bg-0); }
.plugin-desc { margin: 0 0 4px; color: var(--text-dim); font-size: 11.5px; }
.manifest { width: 100%; min-height: 110px; padding: 8px; border: 1px solid var(--line); border-radius: var(--radius); background: var(--bg-1); color: var(--text); font-family: var(--mono); font-size: 11px; resize: vertical; }
.manifest:focus { outline: none; border-color: var(--accent); }
.manifest-error { margin: 0; color: var(--err); font-size: 11px; }
</style>
