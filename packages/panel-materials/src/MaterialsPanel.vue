<script setup lang="ts">
import { computed, ref } from "vue";
import { store, type Material } from "@b2d/editor-core";

const activeName = ref<string | null>(null);
const active = computed<Material | null>(
  () => store.state.materials.find((material) => material.name === activeName.value) ?? store.state.materials[0] ?? null
);

const blendModes = ["alpha", "additive", "multiply", "screen"] as const;

function create(): void {
  const name = `Material ${store.state.materials.length + 1}`;
  store.state.materials.push({
    name,
    shader: "default",
    blendMode: "alpha",
    parameters: { roughness: 0.5, metallic: 0, emission: 0 }
  });
  activeName.value = name;
  store.log("info", `Dodano materiał ${name}`);
}

function remove(material: Material): void {
  store.state.materials = store.state.materials.filter((entry) => entry.name !== material.name);
  store.log("warn", `Usunięto materiał ${material.name}`);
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
</script>

<template>
  <div class="materials-root">
    <div class="tabs">
      <button class="btn" @click="create">+ Materiał</button>
      <button class="btn" :disabled="active === null" @click="active && remove(active)">Usuń</button>
      <span class="spacer" />
      <span class="badge">{{ store.state.materials.length }} materiałów</span>
    </div>
    <div class="materials-body">
      <aside class="materials-list">
        <p v-if="store.state.materials.length === 0" class="empty">Brak materiałów — dodaj pierwszy</p>
        <button
          v-for="material in store.state.materials"
          :key="material.name"
          class="material-item"
          :aria-selected="active?.name === material.name"
          @click="activeName = material.name"
        >
          <span class="material-swatch" :style="{ background: preview(material) }" />
          <span class="label">{{ material.name }}</span>
          <span class="badge">{{ material.blendMode }}</span>
        </button>
      </aside>
      <section v-if="active" class="material-detail">
        <div class="material-preview" :style="{ background: preview(active) }">
          <span>{{ active.name }}</span>
        </div>
        <div class="group">
          <div class="group-head">Shader</div>
          <div class="group-body">
            <label class="field">
              <span class="field-label">Program</span>
              <input class="input" v-model="active.shader" />
            </label>
            <label class="field">
              <span class="field-label">Blend</span>
              <select class="input" v-model="active.blendMode">
                <option v-for="mode in blendModes" :key="mode" :value="mode">{{ mode }}</option>
              </select>
            </label>
          </div>
        </div>
        <div class="group">
          <div class="group-head">Parametry</div>
          <div class="group-body">
            <label v-for="(value, key) in active.parameters" :key="key" class="field">
              <span class="field-label">{{ key }}</span>
              <input
                class="input"
                type="range"
                min="0"
                max="1"
                step="0.01"
                :value="value"
                @input="setParameter(active, String(key), ($event.target as HTMLInputElement).value)"
              />
            </label>
            <button class="btn" @click="addParameter(active)">+ Parametr</button>
          </div>
        </div>
      </section>
      <section v-else class="material-detail material-detail-empty">
        <p class="empty">Wybierz materiał, aby edytować jego parametry</p>
      </section>
    </div>
  </div>
</template>

<style scoped>
.materials-root { display: flex; flex-direction: column; flex: 1 1 auto; min-height: 0; }
.materials-body { display: grid; grid-template-columns: minmax(160px, 220px) minmax(0, 1fr); gap: 1px; flex: 1 1 auto; min-height: 0; background: var(--line); }
.materials-list { display: flex; flex-direction: column; gap: 2px; padding: 8px; overflow: auto; background: var(--bg-1); }
.material-item { display: flex; align-items: center; gap: 8px; height: 30px; padding: 0 8px; border: 1px solid transparent; border-radius: 5px; background: transparent; color: var(--text); font: inherit; font-size: 11.5px; cursor: pointer; text-align: left; }
.material-item:hover { background: var(--bg-2); }
.material-item[aria-selected="true"] { background: var(--accent-soft); border-color: rgba(75, 159, 255, 0.35); }
.material-swatch { width: 16px; height: 16px; border-radius: 4px; border: 1px solid var(--line); flex: 0 0 auto; }
.material-detail { display: flex; flex-direction: column; gap: 8px; padding: 10px; overflow: auto; background: var(--bg-0); }
.material-detail-empty { display: grid; place-items: center; }
.material-preview { display: grid; place-items: center; height: 96px; border-radius: var(--radius); border: 1px solid var(--line); font-size: 11px; letter-spacing: 0.08em; text-transform: uppercase; color: rgba(255, 255, 255, 0.82); }
</style>
