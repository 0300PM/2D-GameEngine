<script setup lang="ts">
import { computed } from "vue";
import { store, type CommandRegistry } from "@b2d/editor-core";
import MenuBar from "./MenuBar.vue";

const props = defineProps<{
  commands: CommandRegistry;
  playing: boolean;
  onLayout: (layout: "single" | "split" | "quad") => void;
  onFocus: (panel: string) => void;
  onResetLayout: () => void;
}>();
const emit = defineEmits<{ (event: "play"): void; (event: "pause"): void; (event: "step"): void }>();

function run(id: string): void {
  try {
    props.commands.execute(id);
  } catch (error) {
    store.log("error", String(error));
  }
}

function undo(): void {
  if (store.undo()) store.log("info", "Cofnięto zmianę");
}

function redo(): void {
  if (store.redo()) store.log("info", "Ponowiono zmianę");
}

function save(): void {
  try {
    localStorage.setItem("b2d.studio.scene", JSON.stringify(store.state.scene, null, 2));
    store.log("success", "Scena zapisana");
  } catch (error) {
    store.log("error", `Zapis nie powiódł się: ${String(error)}`);
  }
}

function newObject(): void {
  store.createEntity("GameObject");
  store.log("info", "Utworzono pusty obiekt");
}

function closeApp(): void {
  store.log("warn", "Zamknięcie okna dostępne jest tylko w aplikacji desktopowej");
}

const tools = [
  { id: "viewport.tool.select", label: "Q", title: "Przesuwanie (Q)" },
  { id: "viewport.tool.move", label: "W", title: "Przesuwanie obiektu (W)" },
  { id: "viewport.tool.rotate", label: "E", title: "Obrót (E)" },
  { id: "viewport.tool.scale", label: "R", title: "Skalowanie (R)" }
];

const activeTool = computed(() => store.state.transformTool);
</script>

<template>
  <header class="topbar">
    <MenuBar
      :on-layout="props.onLayout"
      :on-focus="props.onFocus"
      :on-save="save"
      :on-undo="undo"
      :on-redo="redo"
      :on-quick-open="() => run('__quickOpen')"
      :on-new-object="newObject"
      :on-close="closeApp"
    />
    <div class="toolbar">
      <button class="icon-btn" title="Cofnij (Ctrl+Z)" :disabled="!store.canUndo.value" @click="undo">↶</button>
      <button class="icon-btn" title="Ponów (Ctrl+Shift+Z)" :disabled="!store.canRedo.value" @click="redo">↷</button>
      <span class="divider" />
      <button
        v-for="tool in tools"
        :key="tool.id"
        class="icon-btn tool-btn"
        :title="tool.title"
        :aria-pressed="activeTool === tool.id.split('.').pop()"
        @click="run(tool.id)"
      >
        {{ tool.label }}
      </button>
      <span class="divider" />
      <button class="btn" title="Nowy obiekt (Ctrl+N)" @click="newObject">+ Obiekt</button>
      <button class="btn" title="Duplikuj (Ctrl+D)" @click="run('hierarchy.duplicate')">Duplikuj</button>
      <button class="btn" title="Usuń (Delete)" @click="run('hierarchy.delete')">Usuń</button>
      <span class="divider" />
      <div class="playbar">
        <button class="icon-btn play" :aria-pressed="playing" title="Play (F5)" @click="emit('play')">▶</button>
        <button class="icon-btn" title="Pauza" @click="emit('pause')">❚❚</button>
        <button class="icon-btn" title="Krok" @click="emit('step')">❚▶</button>
      </div>
      <span class="divider" />
      <button class="icon-btn" title="Układ: pojedynczy" @click="props.onLayout('single')">▣</button>
      <button class="icon-btn" title="Układ: podzielony" @click="props.onLayout('split')">◫</button>
      <button class="icon-btn" title="Układ: siatka 2×2" @click="props.onLayout('quad')">⊞</button>
      <button class="icon-btn" title="Przywróć domyślny układ paneli" @click="props.onResetLayout()">⟲</button>
      <span class="spacer" />
      <button class="btn" title="Zapisz scenę (Ctrl+S)" @click="save">Zapisz</button>
      <span class="badge">{{ store.entityCount.value }} obiektów</span>
      <span class="badge">{{ Math.round(store.state.zoom * 100) }}%</span>
    </div>
  </header>
</template>
