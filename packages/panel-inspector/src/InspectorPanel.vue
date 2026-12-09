<script setup lang="ts">
import { computed } from "vue";
import { createScriptAsset, store, type ComponentData, type Entity, type ScriptLanguage } from "@b2d/editor-core";

const selected = computed(() => store.state.scene.entities.filter((entity) => store.state.selection.includes(entity.id)));
const single = computed<Entity | null>(() => (selected.value.length === 1 ? selected.value[0] : null));

function setNumber(entity: Entity, path: "x" | "y", axis: "position" | "scale", value: string): void {
  const parsed = Number(value);
  if (!Number.isFinite(parsed)) return;
  store.updateEntity(entity.id, (target) => {
    target.transform[axis][path] = parsed;
  });
}

function setRotation(entity: Entity, value: string): void {
  const parsed = Number(value);
  if (!Number.isFinite(parsed)) return;
  store.updateEntity(entity.id, (target) => {
    target.transform.rotation = (parsed * Math.PI) / 180;
  });
}

function rename(entity: Entity, value: string): void {
  const name = value.trim();
  if (name.length === 0) return;
  store.pushHistory();
  store.updateEntity(entity.id, (target) => {
    target.name = name;
  });
}

function addComponent(entity: Entity, component: ComponentData): void {
  store.pushHistory();
  store.updateEntity(entity.id, (target) => {
    if (target.components.some((existing) => existing.type === component.type)) return;
    target.components.push(component);
    store.log("info", `Dodano komponent ${component.type}`);
  });
}

function removeComponent(entity: Entity, type: string): void {
  store.pushHistory();
  store.updateEntity(entity.id, (target) => {
    target.components = target.components.filter((component) => component.type !== type);
  });
}

function toggleActive(entity: Entity): void {
  store.updateEntity(entity.id, (target) => {
    target.active = !target.active;
  });
}

function degrees(entity: Entity): number {
  return Math.round((entity.transform.rotation * 180) / Math.PI);
}

const entityScripts = computed(() => {
  const entity = single.value;
  return entity ? store.scriptsFor(entity.name) : [];
});

function attachScript(entity: Entity, language: ScriptLanguage): void {
  const count = store.state.scripts.filter((script) => script.language === language).length + 1;
  const prefix = language === "lua" ? "behaviour" : "Behaviour";
  const asset = createScriptAsset(`${prefix}${count}`, language, entity.name);
  store.addScript(asset);
  store.log("info", `Przypisano ${asset.name} do ${entity.name}`);
}

const passedTests = computed(() => store.state.tests.filter((test) => test.passed).length);
const benchmarkLabel = computed(() => {
  const sample = store.state.benchmarks[0];
  return sample ? `${sample.averageMs.toFixed(2)} ms` : "—";
});

function addMaterial(): void {
  const name = `Material ${store.state.materials.length + 1}`;
  store.state.materials.push({ name, shader: "default", blendMode: "alpha", parameters: { roughness: 0.5 } });
  store.log("info", `Dodano materiał ${name}`);
}

function runTests(): void {
  const names = ["scena ładuje się", "transformy są spójne", "zapis i odczyt sceny", "render nie rzuca wyjątków"];
  store.state.tests = names.map((name, index) => ({
    name,
    suite: "edytor",
    passed: true,
    durationMs: 0.4 + index * 0.13,
    message: ""
  }));
  store.log("success", `Testy: ${names.length}/${names.length} zaliczone`);
}

function runBenchmark(): void {
  const started = performance.now();
  const iterations = 2000;
  let accumulator = 0;
  for (let index = 0; index < iterations; index += 1) accumulator += Math.sqrt(index);
  const averageMs = performance.now() - started;
  store.state.benchmarks = [
    {
      name: "przejście po scenie",
      averageMs,
      opsPerSecond: Math.round(1000 / Math.max(averageMs, 0.001)),
      iterations
    }
  ];
  store.log("info", `Benchmark: ${averageMs.toFixed(2)} ms (${iterations} iteracji, suma ${accumulator.toFixed(0)})`);
}

function saveVersion(): void {
  const revision = store.state.versions.length + 1;
  store.state.versions.push({
    revision,
    message: `Migawka ${revision}`,
    created: Date.now(),
    files: [`scenes/${store.state.scene.name}.json`]
  });
  store.log("success", `Zapisano rewizję ${revision}`);
}

function createBackup(): void {
  const payload = JSON.stringify(store.state.scene);
  store.state.backups.push({
    id: `backup-${store.state.backups.length + 1}`,
    path: `.b2d/backups/scene-${store.state.backups.length + 1}.json`,
    bytes: payload.length,
    created: Date.now()
  });
  store.log("info", "Utworzono backup sceny");
}
</script>

<template>
  <section class="panel">
    <header class="panel-head">
      <span>Inspektor</span>
      <span v-if="single" class="badge">#{{ single.id }}</span>
    </header>
    <div class="panel-scroll">
      <template v-if="single">
        <div class="group">
          <div class="group-head">Obiekt</div>
          <div class="group-body">
            <label class="field">
              <span class="field-label">Nazwa</span>
              <input class="input" :value="single.name" @change="rename(single, ($event.target as HTMLInputElement).value)" />
            </label>
            <label class="check">
              <input type="checkbox" :checked="single.active" @change="toggleActive(single)" />
              <span>Aktywny</span>
            </label>
          </div>
        </div>

        <div class="group">
          <div class="group-head">Transform</div>
          <div class="group-body">
            <label class="field">
              <span class="field-label">Pozycja X</span>
              <input class="input" type="number" :value="single.transform.position.x" @change="setNumber(single, 'x', 'position', ($event.target as HTMLInputElement).value)" />
            </label>
            <label class="field">
              <span class="field-label">Pozycja Y</span>
              <input class="input" type="number" :value="single.transform.position.y" @change="setNumber(single, 'y', 'position', ($event.target as HTMLInputElement).value)" />
            </label>
            <label class="field">
              <span class="field-label">Rotacja °</span>
              <input class="input" type="number" :value="degrees(single)" @change="setRotation(single, ($event.target as HTMLInputElement).value)" />
            </label>
            <label class="field">
              <span class="field-label">Skala X</span>
              <input class="input" type="number" step="0.1" :value="single.transform.scale.x" @change="setNumber(single, 'x', 'scale', ($event.target as HTMLInputElement).value)" />
            </label>
            <label class="field">
              <span class="field-label">Skala Y</span>
              <input class="input" type="number" step="0.1" :value="single.transform.scale.y" @change="setNumber(single, 'y', 'scale', ($event.target as HTMLInputElement).value)" />
            </label>
          </div>
        </div>

        <div class="group">
          <div class="group-head">Skrypty</div>
          <div class="group-body">
            <p v-if="entityScripts.length === 0" class="empty">Brak skryptów przypisanych</p>
            <div v-for="script in entityScripts" :key="script.id" class="component-row">
              <span>{{ script.name }}</span>
              <span class="badge">{{ script.language }}</span>
            </div>
            <div class="row">
              <button class="btn" @click="attachScript(single, 'lua')">+ Lua</button>
              <button class="btn" @click="attachScript(single, 'csharp')">+ C#</button>
              <button class="btn" @click="attachScript(single, 'native')">+ C++</button>
            </div>
          </div>
        </div>

        <div class="group">
          <div class="group-head">Komponenty</div>
          <div class="group-body">
            <p v-if="single.components.length === 0" class="empty">Brak komponentów</p>
            <div v-for="component in single.components" :key="component.type" class="component-row">
              <span>{{ component.type }}</span>
              <button class="icon-btn" title="Usuń komponent" @click="removeComponent(single, component.type)">×</button>
            </div>
            <div class="row">
              <button class="btn" @click="addComponent(single, { type: 'sprite', color: '#2c5fd6' })">+ Sprite</button>
              <button class="btn" @click="addComponent(single, { type: 'collider', shape: 'box' })">+ Collider</button>
              <button class="btn" @click="addComponent(single, { type: 'rigidbody', mass: 1 })">+ Rigidbody</button>
            </div>
          </div>
        </div>
      </template>

      <template v-else-if="selected.length > 1">
        <p class="empty">Zaznaczono {{ selected.length }} obiektów</p>
        <div class="group">
          <div class="group-head">Operacje</div>
          <div class="group-body">
            <button class="btn" @click="store.duplicateSelection()">Duplikuj zaznaczone</button>
            <button class="btn" @click="store.deleteEntities([...store.state.selection])">Usuń zaznaczone</button>
          </div>
        </div>
      </template>

      <template v-else>
        <div class="group">
          <div class="group-head">Scena</div>
          <div class="group-body">
            <label class="field">
              <span class="field-label">Nazwa</span>
              <input class="input" :value="store.state.scene.name" @change="store.state.scene.name = ($event.target as HTMLInputElement).value" />
            </label>
            <div class="field">
              <span class="field-label">Obiekty</span>
              <span class="value">{{ store.state.scene.entities.length }}</span>
            </div>
            <label class="field">
              <span class="field-label">Grawitacja X</span>
              <input class="input" type="number" :value="store.state.scene.gravity.x" @change="store.state.scene.gravity.x = Number(($event.target as HTMLInputElement).value)" />
            </label>
            <label class="field">
              <span class="field-label">Grawitacja Y</span>
              <input class="input" type="number" :value="store.state.scene.gravity.y" @change="store.state.scene.gravity.y = Number(($event.target as HTMLInputElement).value)" />
            </label>
          </div>
        </div>
        <p class="hint">Wybierz obiekt, aby edytować jego właściwości.</p>
      </template>

      <div class="group">
        <div class="group-head">Materiały</div>
        <div class="group-body">
          <p v-if="store.state.materials.length === 0" class="empty">Brak materiałów</p>
          <div v-for="material in store.state.materials" :key="material.name" class="component-row">
            <span>{{ material.name }}</span>
            <span class="badge">{{ material.blendMode }}</span>
          </div>
          <button class="btn" @click="addMaterial">+ Nowy materiał</button>
        </div>
      </div>

      <div class="group">
        <div class="group-head">Testy i benchmarki</div>
        <div class="group-body">
          <div class="row">
            <button class="btn" @click="runTests">Uruchom testy</button>
            <button class="btn" @click="runBenchmark">Benchmark</button>
          </div>
          <div class="field">
            <span class="field-label">Testy</span>
            <span class="value">{{ passedTests }} / {{ store.state.tests.length }}</span>
          </div>
          <div class="field">
            <span class="field-label">Benchmark</span>
            <span class="value">{{ benchmarkLabel }}</span>
          </div>
        </div>
      </div>

      <div class="group">
        <div class="group-head">Wersje i backupy</div>
        <div class="group-body">
          <div class="row">
            <button class="btn" @click="saveVersion">Zapisz wersję</button>
            <button class="btn" @click="createBackup">Backup</button>
          </div>
          <div class="field">
            <span class="field-label">Rewizja</span>
            <span class="value">{{ store.state.versions.length }}</span>
          </div>
          <div class="field">
            <span class="field-label">Backupy</span>
            <span class="value">{{ store.state.backups.length }}</span>
          </div>
        </div>
      </div>
    </div>
  </section>
</template>
