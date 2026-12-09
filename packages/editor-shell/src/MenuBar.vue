<script setup lang="ts">
import { onBeforeUnmount, ref } from "vue";
import { LANGUAGE_SPECS, createScriptAsset, store } from "@b2d/editor-core";

interface MenuItem {
  label: string;
  shortcut?: string;
  separator?: boolean;
  disabled?: boolean;
  run?: () => void;
}

const props = defineProps<{
  onSave: () => void;
  onUndo: () => void;
  onRedo: () => void;
  onQuickOpen: () => void;
  onNewObject: () => void;
  onClose: () => void;
  onLayout: (layout: "single" | "split" | "quad") => void;
  onFocus: (panel: "console" | "hierarchy" | "inspector" | "files" | "graph" | "scripts") => void;
}>();

const open = ref<string | null>(null);

const info = (message: string) => store.log("info", message);

function addObject(name: string, component: string): void {
  const entity = store.createEntity(name);
  entity.components.push({ type: component });
  store.log("success", `Utworzono ${name} (${component})`);
}

function addComponent(component: string): void {
  const targets = store.state.selection;
  if (targets.length === 0) {
    store.log("warn", "Zaznacz obiekt, aby dodać komponent");
    return;
  }
  let added = 0;
  store.pushHistory();
  for (const id of targets) {
    store.updateEntity(id, (entity) => {
      if (entity.components.some((entry) => entry.type === component)) return;
      entity.components.push({ type: component });
      added += 1;
    });
  }
  store.log(added > 0 ? "success" : "warn", added > 0 ? `Dodano ${component} (${added})` : `Komponent ${component} już istnieje`);
}

function addScript(language: keyof typeof LANGUAGE_SPECS): void {
  const entity = store.state.selection[0];
  if (entity === undefined) {
    store.log("warn", "Zaznacz obiekt, aby przypisać skrypt");
    return;
  }
  const name = store.state.scene.entities.find((entry) => entry.id === entity)?.name ?? "Object";
  const slug = language === "csharp" ? `${name}Controller` : language === "lua" ? `${name.toLowerCase()}_controller` : `${name}Behaviour`;
  const asset = createScriptAsset(slug, language, String(entity));
  store.addScript(asset);
  store.log("success", `Dodano skrypt ${slug} (${LANGUAGE_SPECS[language].label})`);
}

function exportProject(): void {
  const payload = {
    project: store.state.projectName,
    scene: store.state.scene,
    materials: store.state.materials,
    scripts: store.state.scripts.map((script) => ({ name: script.name, language: script.language, path: script.filePath }))
  };
  const blob = new Blob([JSON.stringify(payload, null, 2)], { type: "application/json" });
  const url = URL.createObjectURL(blob);
  const link = document.createElement("a");
  link.href = url;
  link.download = `${store.state.projectName.replace(/\s+/g, "-").toLowerCase()}.b2d.json`;
  link.click();
  URL.revokeObjectURL(url);
  store.log("success", "Projekt wyeksportowany do pliku .b2d.json");
}

function resetScene(): void {
  store.reset();
  store.log("warn", "Scena wyczyszczona");
}

function runTests(): void {
  const entities = store.state.scene.entities;
  const results = [
    { name: "Scena zawiera obiekty", pass: entities.length > 0 },
    { name: "Nazwy obiektów unikalne", pass: new Set(entities.map((entry) => entry.name)).size === entities.length },
    { name: "Każdy obiekt ma transform", pass: entities.every((entry) => entry.transform !== undefined) },
    { name: "Grawitacja ustawiona", pass: store.state.scene.gravity.y !== 0 }
  ].map((entry) => ({ ...entry, detail: entry.pass ? "OK" : "Niepowodzenie" }));
  store.state.tests = results.map((entry) => ({
    name: entry.name,
    suite: "Scena",
    passed: entry.pass,
    message: entry.detail,
    durationMs: 0
  }));
  const failed = results.filter((entry) => !entry.pass).length;
  store.log(failed === 0 ? "success" : "error", `Testy: ${results.length - failed}/${results.length} zaliczonych`);
}

const menus: Record<string, MenuItem[]> = {
  Plik: [
    { label: "Nowy projekt…", shortcut: "Ctrl+Shift+N", run: () => info("Nowy projekt tworzy się w Hubie przy starcie aplikacji") },
    { label: "Nowa scena", shortcut: "Ctrl+Alt+N", run: resetScene },
    { label: "Otwórz scenę z pliku…", shortcut: "Ctrl+O", run: () => props.onFocus("files") },
    { label: "", separator: true },
    { label: "Zapisz scenę", shortcut: "Ctrl+S", run: () => props.onSave() },
    { label: "Zapisz jako…", shortcut: "Ctrl+Shift+S", run: () => props.onSave() },
    { label: "", separator: true },
    { label: "Eksportuj projekt (.b2d.json)", shortcut: "Ctrl+E", run: exportProject },
    { label: "", separator: true },
    { label: "Zamknij", shortcut: "Alt+F4", run: () => props.onClose() }
  ],
  Edycja: [
    { label: "Cofnij", shortcut: "Ctrl+Z", disabled: !store.canUndo.value, run: () => props.onUndo() },
    { label: "Ponów", shortcut: "Ctrl+Shift+Z", disabled: !store.canRedo.value, run: () => props.onRedo() },
    { label: "", separator: true },
    { label: "Kopiuj zaznaczenie", shortcut: "Ctrl+C", run: () => { store.copySelection(); info(`Skopiowano ${store.state.clipboard.length} obiekt(y)`); } },
    { label: "Wklej", shortcut: "Ctrl+V", disabled: store.state.clipboard.length === 0, run: () => { const pasted = store.pasteClipboard(); info(`Wklejono ${pasted.length} obiekt(y)`); } },
    { label: "Duplikuj obiekt", shortcut: "Ctrl+D", run: () => { const copies = store.duplicateSelection(); info(copies.length > 0 ? `Zduplikowano ${copies.length} obiekt(y)` : "Brak zaznaczenia"); } },
    { label: "Usuń obiekt", shortcut: "Delete", run: () => { const removed = store.deleteEntities([...store.state.selection]); info(removed > 0 ? `Usunięto ${removed} obiekt(y)` : "Brak zaznaczenia"); } },
    { label: "", separator: true },
    { label: "Zaznacz wszystko", shortcut: "Ctrl+A", run: () => { store.select(store.state.scene.entities.map((entry) => entry.id)); info("Zaznaczono wszystkie obiekty"); } },
    { label: "Odznacz", shortcut: "Esc", run: () => store.clearSelection() },
    { label: "", separator: true },
    { label: "Szukaj polecenia…", shortcut: "Ctrl+K", run: () => props.onQuickOpen() }
  ],
  Obiekt: [
    { label: "Pusty obiekt", shortcut: "Ctrl+N", run: () => props.onNewObject() },
    { label: "Sprite", run: () => addObject("Sprite", "SpriteRenderer") },
    { label: "Ciało fizyczne 2D", run: () => addObject("Rigidbody", "Rigidbody2D") },
    { label: "Kamera 2D", run: () => addObject("Camera", "Camera2D") },
    { label: "", separator: true },
    { label: "Światło 2D", run: () => addObject("Light", "Light2D") },
    { label: "Strefa dźwięku", run: () => addObject("AudioZone", "AudioSource") },
    { label: "Tekst", run: () => addObject("Text", "TextRenderer") },
    { label: "Cząsteczki", run: () => addObject("Particles", "ParticleEmitter") }
  ],
  Komponent: [
    { label: "Rigidbody2D", run: () => addComponent("Rigidbody2D") },
    { label: "Box Collider 2D", run: () => addComponent("BoxCollider2D") },
    { label: "Circle Collider 2D", run: () => addComponent("CircleCollider2D") },
    { label: "Animator", run: () => addComponent("Animator") },
    { label: "Particle Emitter", run: () => addComponent("ParticleEmitter") },
    { label: "", separator: true },
    { label: "Skrypt Lua", run: () => addScript("lua") },
    { label: "Skrypt C#", run: () => addScript("csharp") },
    { label: "Skrypt C++", run: () => addScript("native") },
    { label: "Graf węzłów", run: () => addScript("visual") }
  ],
  Narzędzia: [
    { label: "Paleta poleceń", shortcut: "Ctrl+K", run: () => props.onQuickOpen() },
    { label: "Uruchom testy sceny", run: runTests },
    { label: "Konsola", run: () => props.onFocus("console") },
    { label: "Skrypty", run: () => props.onFocus("scripts") },
    { label: "Pliki projektu", run: () => props.onFocus("files") },
    { label: "Graf węzłów", run: () => props.onFocus("graph") }
  ],
  Okno: [
    { label: "Układ domyślny", run: () => props.onLayout("split") },
    { label: "Siatka 2×2 widoków", run: () => props.onLayout("quad") },
    { label: "Pojedynczy widok", run: () => props.onLayout("single") },
    { label: "", separator: true },
    { label: "Hierarchia", run: () => props.onFocus("hierarchy") },
    { label: "Inspektor", run: () => props.onFocus("inspector") }
  ],
  Pomoc: [
    { label: "Skróty klawiszowe", shortcut: "F1", run: () => info("Ctrl+Z/Y, Ctrl+C/V, Ctrl+D, Ctrl+A, Delete, Ctrl+S, Ctrl+K, Q/W/E/R, F5") },
    { label: "O programie B2D Studio", run: () => store.log("success", "B2D Studio 1.0.0 — silnik 2D") }
  ]
};

function toggle(name: string): void {
  open.value = open.value === name ? null : name;
}

function hover(name: string): void {
  if (open.value !== null) open.value = name;
}

function pick(item: MenuItem): void {
  if (item.separator || item.disabled) return;
  open.value = null;
  item.run?.();
}

function onDocumentPointerDown(event: PointerEvent): void {
  const target = event.target as HTMLElement | null;
  if (target?.closest(".menubar")) return;
  open.value = null;
}

window.addEventListener("pointerdown", onDocumentPointerDown);
onBeforeUnmount(() => window.removeEventListener("pointerdown", onDocumentPointerDown));
</script>

<template>
  <nav class="menubar">
    <span class="menubar-brand">B2D <b>Studio</b></span>
    <div v-for="(items, name) in menus" :key="name" class="menubar-item">
      <button
        class="menubar-button"
        :aria-expanded="open === name"
        @click="toggle(name)"
        @pointerenter="hover(name)"
      >
        {{ name }}
      </button>
      <ul v-if="open === name" class="menubar-menu">
        <template v-for="(item, index) in items" :key="index">
          <li v-if="item.separator" class="menubar-separator" />
          <li v-else>
            <button class="menubar-entry" :disabled="item.disabled" @click="pick(item)">
              <span>{{ item.label }}</span>
              <span v-if="item.shortcut" class="menubar-shortcut">{{ item.shortcut }}</span>
            </button>
          </li>
        </template>
      </ul>
    </div>
    <span class="spacer" />
    <span class="menubar-hint">{{ store.state.projectName }}</span>
  </nav>
</template>
