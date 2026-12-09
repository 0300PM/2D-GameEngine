<script setup lang="ts">
import { computed, ref } from "vue";
import { store, type EditorPlugin } from "@b2d/editor-core";

type Category = "all" | "panel" | "system" | "scripting" | "asset" | "integration";

interface InstalledPlugin {
  id: string;
  name: string;
  version: string;
  author: string;
  description: string;
  category: Exclude<Category, "all">;
  tags: string[];
  enabled: boolean;
  source: "builtin" | "external";
  permissions: string[];
}

const props = defineProps<{ plugins: EditorPlugin[] }>();

const category = ref<Category>("all");
const search = ref("");
const selectedId = ref<string | null>(null);
const installed = ref<InstalledPlugin[]>([]);
const manifestText = ref("");
const manifestErrors = ref<string[]>([]);
const showInstaller = ref(false);

const catalog: Omit<InstalledPlugin, "enabled" | "source" | "permissions">[] = [
  {
    id: "b2d.pixel-art-importer",
    name: "Pixel Art Importer",
    version: "1.2.0",
    author: "B2D Labs",
    description: "Automatyczne cięcie atlasów, wykrywanie siatki i ustawienia nearest dla sprite'ów pikselowych.",
    category: "asset",
    tags: ["sprite", "atlas", "pixel-art"]
  },
  {
    id: "b2d.tilemap-editor",
    name: "Tilemap Editor",
    version: "2.0.1",
    author: "B2D Labs",
    description: "Edytor map kafelkowych z warstwami, autotile i kolizjami generowanymi z tilesetu.",
    category: "panel",
    tags: ["tilemap", "level", "collision"]
  },
  {
    id: "b2d.lua-debugger",
    name: "Lua Debugger",
    version: "1.0.4",
    author: "Community",
    description: "Punkty przerwania, krokowanie i podgląd zmiennych dla skryptów Lua.",
    category: "scripting",
    tags: ["lua", "debugger", "breakpoints"]
  },
  {
    id: "b2d.csharp-bridge",
    name: "C# Bridge",
    version: "0.9.0",
    author: "Community",
    description: "Most do zewnętrznego kompilatora C# z raportowaniem błędów w inspektorze.",
    category: "scripting",
    tags: ["csharp", "compiler"]
  },
  {
    id: "b2d.physics-debug",
    name: "Physics Debug Draw",
    version: "1.1.0",
    author: "B2D Labs",
    description: "Rysowanie kształtów kolizji, kontaktów i wektorów prędkości w widoku sceny.",
    category: "system",
    tags: ["physics", "debug", "collision"]
  },
  {
    id: "b2d.audio-mixer",
    name: "Audio Mixer",
    version: "1.3.2",
    author: "Community",
    description: "Miksery, grupy kanałów i efekty dla assetów dźwiękowych.",
    category: "asset",
    tags: ["audio", "mixer"]
  },
  {
    id: "b2d.git-panel",
    name: "Git Panel",
    version: "2.1.0",
    author: "Community",
    description: "Status repozytorium, commity i podgląd diffów bez opuszczania edytora.",
    category: "integration",
    tags: ["git", "version-control"]
  },
  {
    id: "b2d.itch-publisher",
    name: "itch.io Publisher",
    version: "1.0.0",
    author: "Community",
    description: "Eksport buildu i publikacja wersji na itch.io jednym poleceniem.",
    category: "integration",
    tags: ["export", "itch", "publish"]
  },
  {
    id: "b2d.atlas-packer",
    name: "Atlas Packer",
    version: "1.4.1",
    author: "B2D Labs",
    description: "Pakowanie tekstur do atlasu z paddingiem i generowaniem metadanych.",
    category: "asset",
    tags: ["atlas", "texture", "packing"]
  },
  {
    id: "b2d.light2d",
    name: "Light2D",
    version: "1.0.2",
    author: "B2D Labs",
    description: "Światła punktowe i kierunkowe dla scen 2D z normal mappingiem.",
    category: "system",
    tags: ["lighting", "rendering"]
  }
];

const active = computed<InstalledPlugin | null>(
  () => allPlugins.value.find((plugin) => plugin.id === selectedId.value) ?? null
);

const allPlugins = computed<InstalledPlugin[]>(() => {
  const loadedCount = (props.plugins ?? []).length;
  const loaded: InstalledPlugin[] = (props.plugins ?? []).map((plugin) => ({
    id: plugin.id,
    name: plugin.name,
    version: plugin.version,
    author: plugin.author ?? "B2D",
    description: plugin.description ?? "",
    category: (plugin.category ?? "panel") as InstalledPlugin["category"],
    tags: Array.isArray(plugin.tags) ? [...plugin.tags] : [],
    enabled: true,
    source: "builtin",
    permissions: []
  }));
  return loadedCount === 0 ? installed.value : [...loaded, ...installed.value];
});

const visible = computed(() => {
  const needle = search.value.trim().toLowerCase();
  return allPlugins.value.filter((plugin) => {
    const matchesCategory = category.value === "all" || plugin.category === category.value;
    const matchesSearch =
      needle.length === 0 ||
      plugin.name.toLowerCase().includes(needle) ||
      plugin.description.toLowerCase().includes(needle) ||
      plugin.tags.some((tag) => tag.includes(needle));
    return matchesCategory && matchesSearch;
  });
});

const marketplace = computed(() => catalog.filter((entry) => !allPlugins.value.some((plugin) => plugin.id === entry.id)));

const categories: Array<{ id: Category; label: string }> = [
  { id: "all", label: "Wszystko" },
  { id: "panel", label: "Panele" },
  { id: "system", label: "System" },
  { id: "scripting", label: "Skrypty" },
  { id: "asset", label: "Assety" },
  { id: "integration", label: "Integracje" }
];

const idPattern = /^[a-z0-9][a-z0-9-]*$/;
const versionPattern = /^\d+\.\d+\.\d+$/;
const permissions = ["systems", "importers", "panels", "events", "scenes", "assets", "storage"];

function install(entry: (typeof catalog)[number]): void {
  if (allPlugins.value.some((plugin) => plugin.id === entry.id)) return;
  installed.value.push({ ...entry, enabled: true, source: "external", permissions: ["panels"] });
  store.log("success", `Zainstalowano plugin ${entry.name}`);
}

function toggle(plugin: InstalledPlugin): void {
  plugin.enabled = !plugin.enabled;
  store.log(plugin.enabled ? "info" : "warn", `Plugin ${plugin.name} ${plugin.enabled ? "włączony" : "wyłączony"}`);
}

function remove(plugin: InstalledPlugin): void {
  if (plugin.source === "builtin") {
    store.log("warn", `Plugin wbudowany ${plugin.name} można tylko wyłączyć`);
    return;
  }
  installed.value = installed.value.filter((entry) => entry.id !== plugin.id);
  if (selectedId.value === plugin.id) selectedId.value = null;
  store.log("warn", `Odinstalowano plugin ${plugin.name}`);
}

function validateManifest(): boolean {
  manifestErrors.value = [];
  let parsed: Record<string, unknown>;
  try {
    parsed = JSON.parse(manifestText.value) as Record<string, unknown>;
  } catch (error) {
    manifestErrors.value = [`Niepoprawny JSON: ${String(error)}`];
    return false;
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
  if (Array.isArray(parsed.permissions)) {
    for (const permission of parsed.permissions) {
      if (typeof permission !== "string" || !permissions.includes(permission)) {
        manifestErrors.value.push(`Nieznane uprawnienie: ${String(permission)}`);
      }
    }
  }
  return manifestErrors.value.length === 0;
}

function installFromManifest(): void {
  if (!validateManifest()) return;
  const parsed = JSON.parse(manifestText.value) as Record<string, unknown>;
  const id = String(parsed.id);
  if (allPlugins.value.some((plugin) => plugin.id === id)) {
    store.log("warn", `Plugin ${id} jest już zainstalowany`);
    return;
  }
  installed.value.push({
    id,
    name: String(parsed.name ?? id),
    version: String(parsed.version),
    author: String(parsed.author ?? "—"),
    description: String(parsed.description ?? ""),
    category: "system",
    tags: Array.isArray(parsed.tags) ? parsed.tags.map(String) : [],
    enabled: true,
    source: "external",
    permissions: Array.isArray(parsed.permissions) ? parsed.permissions.map(String) : []
  });
  store.log("success", `Zainstalowano plugin ${id}`);
  manifestText.value = "";
  showInstaller.value = false;
}

function togglePermission(plugin: InstalledPlugin, permission: string): void {
  plugin.permissions = plugin.permissions.includes(permission)
    ? plugin.permissions.filter((entry) => entry !== permission)
    : [...plugin.permissions, permission];
}
</script>

<template>
  <div class="market-root">
    <div class="tabs">
      <input v-model="search" class="input market-search" type="search" placeholder="Szukaj w marketplace…" />
      <button
        v-for="entry in categories"
        :key="entry.id"
        class="btn btn-sm"
        :aria-pressed="category === entry.id"
        @click="category = entry.id"
      >
        {{ entry.label }}
      </button>
      <span class="spacer" />
      <span class="badge">{{ allPlugins.filter((plugin) => plugin.enabled).length }} / {{ allPlugins.length }} aktywnych</span>
      <button class="btn" :aria-pressed="showInstaller" @click="showInstaller = !showInstaller">Instaluj z manifestu</button>
    </div>

    <div class="market-body">
      <section class="market-main">
        <div class="group">
          <div class="group-head">Zainstalowane ({{ visible.filter((plugin) => plugin.source === 'builtin').length + visible.filter((plugin) => plugin.source === 'external').length }})</div>
          <div class="group-body">
            <p v-if="visible.length === 0" class="empty">Brak pluginów w tej kategorii</p>
            <div class="market-grid">
              <button
                v-for="plugin in visible"
                :key="plugin.id"
                class="market-card"
                :aria-selected="selectedId === plugin.id"
                @click="selectedId = plugin.id"
              >
                <span class="market-card-head">
                  <span class="state-dot" :data-enabled="plugin.enabled" />
                  <span class="label">{{ plugin.name }}</span>
                  <span class="badge">v{{ plugin.version }}</span>
                </span>
                <span class="market-desc">{{ plugin.description }}</span>
                <span class="market-tags">
                  <span class="badge">{{ plugin.category }}</span>
                  <span class="badge" data-source="builtin">{{ plugin.source === "builtin" ? "wbudowany" : "z marketplace" }}</span>
                </span>
              </button>
            </div>
          </div>
        </div>

        <div class="group">
          <div class="group-head">Marketplace ({{ marketplace.length }})</div>
          <div class="group-body">
            <p v-if="marketplace.length === 0" class="empty">Wszystko z katalogu jest już zainstalowane</p>
            <div class="market-grid">
              <div v-for="entry in marketplace" :key="entry.id" class="market-card" data-market="true">
                <span class="market-card-head">
                  <span class="label">{{ entry.name }}</span>
                  <span class="badge">v{{ entry.version }}</span>
                </span>
                <span class="market-desc">{{ entry.description }}</span>
                <span class="market-tags">
                  <span class="badge">{{ entry.author }}</span>
                  <span v-for="tag in entry.tags" :key="tag" class="badge">{{ tag }}</span>
                </span>
                <button class="btn btn-sm" @click.stop="install(entry)">Zainstaluj</button>
              </div>
            </div>
          </div>
        </div>
      </section>

      <aside class="market-side">
        <div v-if="active" class="group">
          <div class="group-head">{{ active.name }}</div>
          <div class="group-body">
            <p class="market-desc">{{ active.description || "Brak opisu" }}</p>
            <div class="field"><span class="field-label">Identyfikator</span><span class="value">{{ active.id }}</span></div>
            <div class="field"><span class="field-label">Wersja</span><span class="value">{{ active.version }}</span></div>
            <div class="field"><span class="field-label">Autor</span><span class="value">{{ active.author }}</span></div>
            <div class="field"><span class="field-label">Kategoria</span><span class="value">{{ active.category }}</span></div>
            <div class="row">
              <button class="btn" @click="toggle(active)">{{ active.enabled ? "Wyłącz" : "Włącz" }}</button>
              <button class="btn" :disabled="active.source === 'builtin'" @click="remove(active)">Odinstaluj</button>
            </div>
          </div>
        </div>
        <div v-if="active && active.source === 'external'" class="group">
          <div class="group-head">Uprawnienia</div>
          <div class="group-body">
            <label v-for="permission in permissions" :key="permission" class="check">
              <input
                type="checkbox"
                :checked="active.permissions.includes(permission)"
                @change="togglePermission(active, permission)"
              />
              <span>{{ permission }}</span>
            </label>
          </div>
        </div>
        <div v-else class="group">
          <div class="group-head">Wybierz plugin</div>
          <div class="group-body"><p class="empty">Kliknij kartę pluginu, aby zobaczyć szczegóły</p></div>
        </div>

        <div v-if="showInstaller" class="group">
          <div class="group-head">Manifest pluginu</div>
          <div class="group-body">
            <textarea
              v-model="manifestText"
              class="manifest"
              spellcheck="false"
              placeholder='{ "id": "moj-plugin", "version": "1.0.0", "engine": "^1.0.0" }'
            />
            <div class="row">
              <button class="btn" @click="installFromManifest">Zainstaluj</button>
              <button class="btn" @click="manifestText = ''">Wyczyść</button>
            </div>
            <p v-for="(error, index) in manifestErrors" :key="index" class="manifest-error">{{ error }}</p>
          </div>
        </div>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.market-root { display: flex; flex-direction: column; flex: 1 1 auto; min-height: 0; }
.market-search { width: 200px; }
.market-body { display: grid; grid-template-columns: minmax(0, 1fr) minmax(220px, 300px); gap: 1px; flex: 1 1 auto; min-height: 0; background: var(--line); }
.market-main { display: flex; flex-direction: column; gap: 8px; padding: 8px; overflow: auto; background: var(--bg-0); }
.market-side { display: flex; flex-direction: column; gap: 8px; padding: 8px; overflow: auto; background: var(--bg-1); }
.market-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(210px, 1fr)); gap: 6px; }
.market-card { display: flex; flex-direction: column; gap: 5px; padding: 8px; border: 1px solid var(--line-soft); border-radius: 6px; background: var(--bg-1); color: var(--text); font: inherit; text-align: left; }
.market-card[data-market="true"] { background: var(--bg-2); }
.market-card[aria-selected="true"] { border-color: var(--accent); background: var(--accent-soft); }
.market-card-head { display: flex; align-items: center; gap: 6px; font-size: 11.5px; font-weight: 600; }
.market-desc { color: var(--text-dim); font-size: 11px; line-height: 1.4; }
.market-tags { display: flex; flex-wrap: wrap; gap: 4px; }
.badge[data-source="builtin"] { color: var(--accent); }
.state-dot { width: 7px; height: 7px; border-radius: 50%; background: var(--text-mute); flex: 0 0 auto; }
.state-dot[data-enabled="true"] { background: var(--ok); }
.manifest { width: 100%; min-height: 110px; padding: 8px; border: 1px solid var(--line); border-radius: var(--radius); background: var(--bg-0); color: var(--text); font-family: var(--mono); font-size: 11px; resize: vertical; }
.manifest-error { margin: 0; color: var(--err); font-size: 11px; }
</style>
