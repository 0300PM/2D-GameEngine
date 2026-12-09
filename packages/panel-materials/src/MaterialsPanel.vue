<script setup lang="ts">
import { computed, ref } from "vue";
import { store, type AssetItem, type AssetKind, type Material } from "@b2d/editor-core";

const kinds: Array<{ id: AssetKind; label: string; accept: string }> = [
  { id: "sprite", label: "Sprite", accept: "image/*" },
  { id: "texture", label: "Tekstura", accept: "image/*" },
  { id: "tileset", label: "Tileset", accept: "image/*" },
  { id: "sound", label: "Dźwięk", accept: "audio/*" },
  { id: "font", label: "Font", accept: ".ttf,.otf,.woff,.woff2" },
  { id: "prefab", label: "Prefab", accept: ".json" },
  { id: "data", label: "Dane", accept: ".json,.csv,.txt" }
];

const activeMaterialName = ref<string | null>(null);
const activeAssetId = ref<string | null>(null);
const filter = ref<AssetKind | "all">("all");
const fileInput = ref<HTMLInputElement | null>(null);
const pendingKind = ref<AssetKind>("sprite");
const dragOver = ref(false);

const materials = computed(() => store.state.materials);
const assets = computed(() =>
  filter.value === "all" ? store.state.assets : store.state.assets.filter((asset) => asset.kind === filter.value)
);
const activeMaterial = computed<Material | null>(
  () => materials.value.find((material) => material.name === activeMaterialName.value) ?? materials.value[0] ?? null
);
const activeAsset = computed<AssetItem | null>(
  () => store.state.assets.find((asset) => asset.id === activeAssetId.value) ?? null
);

const blendModes = ["alpha", "additive", "multiply", "screen"] as const;

function addMaterial(): void {
  const name = `Material ${store.state.materials.length + 1}`;
  store.addMaterial({ name, shader: "default", blendMode: "alpha", parameters: { roughness: 0.5, metallic: 0, emission: 0 } });
  activeMaterialName.value = name;
}

function removeMaterial(material: Material): void {
  store.removeMaterial(material.name);
  activeMaterialName.value = null;
}

function setParameter(material: Material, key: string, value: string): void {
  const parsed = Number(value);
  if (!Number.isFinite(parsed)) return;
  material.parameters[key] = Math.min(1, Math.max(0, parsed));
}

function addParameter(material: Material): void {
  const key = window.prompt("Nazwa parametru", "opacity");
  if (!key || key.trim().length === 0) return;
  material.parameters[key.trim()] = 1;
}

function preview(material: Material): string {
  const roughness = material.parameters.roughness ?? 0.5;
  const lightness = 34 + roughness * 26;
  return `linear-gradient(135deg, hsl(214 92% ${lightness}%), hsl(214 60% ${lightness * 0.55}%))`;
}

function pickFiles(kind: AssetKind): void {
  pendingKind.value = kind;
  fileInput.value?.click();
}

function readFiles(fileList: FileList | null, kind: AssetKind): void {
  if (!fileList) return;
  for (const file of Array.from(fileList)) {
    const reader = new FileReader();
    reader.onload = () => {
      const source = String(reader.result ?? "");
      const asset: AssetItem = {
        id: `asset-${Date.now()}-${Math.floor(Math.random() * 1000)}`,
        name: file.name.replace(/\.[^.]+$/, ""),
        kind,
        source,
        width: 0,
        height: 0,
        bytes: file.size,
        color: "#4b9fff",
        tags: [],
        pivot: { x: 0.5, y: 0.5 },
        pixelsPerUnit: 100,
        filter: "nearest",
        wrap: "clamp",
        folder: ""
      };
      if (kind === "sprite" || kind === "texture" || kind === "tileset") {
        const image = new Image();
        image.onload = () => {
          asset.width = image.naturalWidth;
          asset.height = image.naturalHeight;
        };
        image.src = source;
      }
      store.addAsset(asset);
      activeAssetId.value = asset.id;
    };
    reader.readAsDataURL(file);
  }
}

function onFilePicked(event: Event): void {
  const input = event.target as HTMLInputElement;
  readFiles(input.files, pendingKind.value);
  input.value = "";
}

function onDrop(event: DragEvent): void {
  dragOver.value = false;
  readFiles(event.dataTransfer?.files ?? null, pendingKind.value);
}

function removeAsset(asset: AssetItem): void {
  store.removeAsset(asset.id);
  activeAssetId.value = null;
}

function addTag(asset: AssetItem): void {
  const tag = window.prompt("Nowy tag", "environment");
  if (!tag || tag.trim().length === 0) return;
  if (!asset.tags.includes(tag.trim())) asset.tags.push(tag.trim());
}

function assignToSelection(asset: AssetItem): void {
  const targets = store.state.selection;
  if (targets.length === 0) {
    store.log("warn", "Zaznacz obiekt, aby przypisać asset");
    return;
  }
  store.pushHistory();
  for (const id of targets) {
    store.updateEntity(id, (entity) => {
      entity.components = entity.components.filter((component) => component.type !== "SpriteRenderer");
      entity.components.push({ type: "SpriteRenderer", assetId: asset.id, assetName: asset.name });
    });
  }
  store.log("success", `Przypisano ${asset.name} do ${targets.length} obiekt(ów)`);
}

function assetSwatch(asset: AssetItem): string {
  return asset.source.startsWith("data:image") ? `url(${asset.source})` : asset.color;
}

function formatBytes(bytes: number): string {
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} kB`;
  return `${(bytes / 1024 / 1024).toFixed(2)} MB`;
}
</script>

<template>
  <div class="assets-root">
    <div class="tabs">
      <button class="btn" @click="pickFiles('sprite')">+ Wgraj asset</button>
      <button class="btn" @click="addMaterial">+ Materiał</button>
      <button class="btn" :disabled="activeMaterial === null" @click="activeMaterial && removeMaterial(activeMaterial)">Usuń materiał</button>
      <span class="spacer" />
      <span class="badge">{{ store.state.assets.length }} assetów</span>
      <span class="badge">{{ materials.length }} materiałów</span>
    </div>

    <div class="assets-body">
      <aside class="asset-list">
        <div class="row">
          <button class="btn btn-sm" :aria-pressed="filter === 'all'" @click="filter = 'all'">Wszystko</button>
          <button
            v-for="kind in kinds"
            :key="kind.id"
            class="btn btn-sm"
            :aria-pressed="filter === kind.id"
            @click="filter = kind.id"
          >
            {{ kind.label }}
          </button>
        </div>
        <div
          class="asset-grid"
          :data-drag="dragOver"
          @dragover.prevent="dragOver = true"
          @dragleave="dragOver = false"
          @drop.prevent="onDrop"
        >
          <p v-if="assets.length === 0" class="empty">
            Brak assetów — przeciągnij pliki tutaj lub kliknij „+ Wgraj asset”
          </p>
          <button
            v-for="asset in assets"
            :key="asset.id"
            class="asset-card"
            :aria-selected="activeAssetId === asset.id"
            @click="activeAssetId = asset.id"
            @dblclick="assignToSelection(asset)"
          >
            <span class="asset-thumb" :style="{ backgroundImage: assetSwatch(asset) }" />
            <span class="asset-name">{{ asset.name }}</span>
            <span class="asset-meta">{{ asset.kind }} · {{ asset.width }}×{{ asset.height }}</span>
          </button>
        </div>
      </aside>

      <section class="asset-detail">
        <template v-if="activeAsset">
          <div class="group">
            <div class="group-head">Asset</div>
            <div class="group-body">
              <div class="asset-preview" :style="{ backgroundImage: assetSwatch(activeAsset) }" />
              <label class="field">
                <span class="field-label">Nazwa</span>
                <input class="input" :value="activeAsset.name" @change="store.updateAsset(activeAsset.id, (entry) => { entry.name = ($event.target as HTMLInputElement).value; })" />
              </label>
              <label class="field">
                <span class="field-label">Rodzaj</span>
                <select class="input" :value="activeAsset.kind" @change="store.updateAsset(activeAsset.id, (entry) => { entry.kind = ($event.target as HTMLSelectElement).value as AssetKind; })">
                  <option v-for="kind in kinds" :key="kind.id" :value="kind.id">{{ kind.label }}</option>
                </select>
              </label>
              <div class="field"><span class="field-label">Wymiary</span><span class="value">{{ activeAsset.width }} × {{ activeAsset.height }}</span></div>
              <div class="field"><span class="field-label">Rozmiar</span><span class="value">{{ formatBytes(activeAsset.bytes) }}</span></div>
              <div class="row">
                <button class="btn" @click="assignToSelection(activeAsset)">Przypisz do zaznaczenia</button>
                <button class="btn" @click="removeAsset(activeAsset)">Usuń</button>
              </div>
            </div>
          </div>
          <div class="group">
            <div class="group-head">Ustawienia importu</div>
            <div class="group-body">
              <label class="field">
                <span class="field-label">Pivot X</span>
                <input class="input" type="number" step="0.1" :value="activeAsset.pivot.x" @change="activeAsset.pivot.x = Number(($event.target as HTMLInputElement).value)" />
              </label>
              <label class="field">
                <span class="field-label">Pivot Y</span>
                <input class="input" type="number" step="0.1" :value="activeAsset.pivot.y" @change="activeAsset.pivot.y = Number(($event.target as HTMLInputElement).value)" />
              </label>
              <label class="field">
                <span class="field-label">Pikseli/jedn.</span>
                <input class="input" type="number" min="1" :value="activeAsset.pixelsPerUnit" @change="activeAsset.pixelsPerUnit = Number(($event.target as HTMLInputElement).value)" />
              </label>
              <label class="field">
                <span class="field-label">Filtr</span>
                <select class="input" :value="activeAsset.filter" @change="activeAsset.filter = ($event.target as HTMLSelectElement).value as 'nearest' | 'linear'">
                  <option value="nearest">nearest</option>
                  <option value="linear">linear</option>
                </select>
              </label>
              <label class="field">
                <span class="field-label">Wrap</span>
                <select class="input" :value="activeAsset.wrap" @change="activeAsset.wrap = ($event.target as HTMLSelectElement).value as 'clamp' | 'repeat' | 'mirror'">
                  <option value="clamp">clamp</option>
                  <option value="repeat">repeat</option>
                  <option value="mirror">mirror</option>
                </select>
              </label>
            </div>
          </div>
          <div class="group">
            <div class="group-head">Tagi</div>
            <div class="group-body">
              <div class="row">
                <span v-for="tag in activeAsset.tags" :key="tag" class="badge">{{ tag }}</span>
                <button class="btn btn-sm" @click="addTag(activeAsset)">+ Tag</button>
              </div>
            </div>
          </div>
        </template>

        <template v-else>
          <div class="group">
            <div class="group-head">Materiały</div>
            <div class="group-body">
              <p v-if="materials.length === 0" class="empty">Brak materiałów — dodaj pierwszy</p>
              <button
                v-for="material in materials"
                :key="material.name"
                class="material-item"
                :aria-selected="activeMaterial?.name === material.name"
                @click="activeMaterialName = material.name"
              >
                <span class="material-swatch" :style="{ background: preview(material) }" />
                <span class="label">{{ material.name }}</span>
                <span class="badge">{{ material.blendMode }}</span>
              </button>
            </div>
          </div>
          <div v-if="activeMaterial" class="group">
            <div class="group-head">Materiał: {{ activeMaterial.name }}</div>
            <div class="group-body">
              <label class="field">
                <span class="field-label">Shader</span>
                <input class="input" v-model="activeMaterial.shader" />
              </label>
              <label class="field">
                <span class="field-label">Blend</span>
                <select class="input" v-model="activeMaterial.blendMode">
                  <option v-for="mode in blendModes" :key="mode" :value="mode">{{ mode }}</option>
                </select>
              </label>
              <label v-for="(value, key) in activeMaterial.parameters" :key="key" class="field">
                <span class="field-label">{{ key }}</span>
                <input
                  class="input"
                  type="range"
                  min="0"
                  max="1"
                  step="0.01"
                  :value="value"
                  @input="setParameter(activeMaterial, String(key), ($event.target as HTMLInputElement).value)"
                />
              </label>
              <button class="btn" @click="addParameter(activeMaterial)">+ Parametr</button>
            </div>
          </div>
        </template>
      </section>
    </div>
    <input ref="fileInput" class="hidden-input" type="file" multiple :accept="kinds.find((kind) => kind.id === pendingKind)?.accept" @change="onFilePicked" />
  </div>
</template>

<style scoped>
.assets-root { display: flex; flex-direction: column; flex: 1 1 auto; min-height: 0; }
.assets-body { display: grid; grid-template-columns: minmax(230px, 1fr) minmax(220px, 300px); gap: 1px; flex: 1 1 auto; min-height: 0; background: var(--line); }
.asset-list { display: flex; flex-direction: column; gap: 6px; padding: 8px; overflow: auto; background: var(--bg-1); }
.asset-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(104px, 1fr)); gap: 6px; align-content: start; min-height: 120px; padding: 4px; border: 1px dashed transparent; border-radius: 6px; }
.asset-grid[data-drag="true"] { border-color: var(--accent); background: var(--accent-soft); }
.asset-card { display: flex; flex-direction: column; gap: 3px; padding: 6px; border: 1px solid var(--line-soft); border-radius: 6px; background: var(--bg-2); color: var(--text); font: inherit; cursor: pointer; text-align: left; }
.asset-card:hover { border-color: #38414f; }
.asset-card[aria-selected="true"] { border-color: var(--accent); background: var(--accent-soft); }
.asset-thumb { height: 56px; border-radius: 4px; background-color: var(--bg-0); background-size: contain; background-repeat: no-repeat; background-position: center; border: 1px solid var(--line-soft); }
.asset-name { font-size: 11px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.asset-meta { font-family: var(--mono); font-size: 9.5px; color: var(--text-mute); }
.asset-detail { display: flex; flex-direction: column; gap: 8px; padding: 10px; overflow: auto; background: var(--bg-0); }
.asset-preview { height: 110px; border-radius: var(--radius); border: 1px solid var(--line); background-color: var(--bg-1); background-size: contain; background-repeat: no-repeat; background-position: center; }
.material-item { display: flex; align-items: center; gap: 8px; height: 28px; padding: 0 8px; border: 1px solid transparent; border-radius: 5px; background: transparent; color: var(--text); font: inherit; font-size: 11.5px; cursor: pointer; text-align: left; }
.material-item:hover { background: var(--bg-2); }
.material-item[aria-selected="true"] { background: var(--accent-soft); border-color: rgba(75, 159, 255, 0.35); }
.material-swatch { width: 16px; height: 16px; border-radius: 4px; border: 1px solid var(--line); flex: 0 0 auto; }
.hidden-input { display: none; }
</style>
