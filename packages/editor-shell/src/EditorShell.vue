<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref } from "vue";
import {
  CommandRegistry,
  PanelRegistry,
  PluginHost,
  loadScene,
  saveScene,
  store,
  type EditorApi,
  type EditorPlugin
} from "@b2d/editor-core";
import PanelSlot from "./PanelSlot.vue";
import StatusBar from "./StatusBar.vue";
import Toolbar from "./Toolbar.vue";
import ViewArea from "./ViewArea.vue";
import QuickOpen from "./QuickOpen.vue";
import { beginResize, layout, resetLayout } from "./layout";

const props = defineProps<{ plugins: EditorPlugin[]; version?: string }>();

const commands = new CommandRegistry();
const panels = new PanelRegistry();
const quickOpen = ref(false);
const activePlugins = ref<string[]>([]);
const ready = ref(false);
const playing = ref(false);
const fps = ref(60);

const api: EditorApi = {
  version: props.version ?? "1.0.0",
  commands,
  panels,
  log: (message, level = "info") => store.log(level, message)
};

const host = new PluginHost(api);

const shortcuts: Array<{ keys: string; command: string }> = [
  { keys: "ctrl+n", command: "hierarchy.create" },
  { keys: "ctrl+d", command: "hierarchy.duplicate" },
  { keys: "ctrl+z", command: "__undo" },
  { keys: "ctrl+shift+z", command: "__redo" },
  { keys: "ctrl+y", command: "__redo" },
  { keys: "ctrl+s", command: "__save" },
  { keys: "ctrl+k", command: "__quickOpen" },
  { keys: "delete", command: "hierarchy.delete" },
  { keys: "q", command: "viewport.tool.select" },
  { keys: "w", command: "viewport.tool.move" },
  { keys: "e", command: "viewport.tool.rotate" },
  { keys: "r", command: "viewport.tool.scale" },
  { keys: "g", command: "viewport.toggleGrid" },
  { keys: "f5", command: "__play" }
];

const internalCommands: Record<string, () => void> = {
  __undo: () => {
    if (store.undo()) store.log("info", "Cofnięto zmianę");
  },
  __redo: () => {
    if (store.redo()) store.log("info", "Ponowiono zmianę");
  },
  __save: () => {
    saveScene(store.state.scene);
    store.log("success", "Scena zapisana");
  },
  __quickOpen: () => {
    quickOpen.value = !quickOpen.value;
  },
  __play: () => {
    playing.value = !playing.value;
    store.log(playing.value ? "success" : "info", playing.value ? "Symulacja uruchomiona" : "Symulacja zatrzymana");
  }
};

function onKeydown(event: KeyboardEvent): void {
  const target = event.target as HTMLElement | null;
  if (target && ["INPUT", "TEXTAREA", "SELECT"].includes(target.tagName)) return;
  const parts: string[] = [];
  if (event.ctrlKey || event.metaKey) parts.push("ctrl");
  if (event.shiftKey) parts.push("shift");
  if (event.altKey) parts.push("alt");
  const key = event.key.toLowerCase();
  if (!["control", "shift", "alt", "meta"].includes(key)) parts.push(key);
  const combo = parts.join("+");
  const binding = shortcuts.find((entry) => entry.keys === combo);
  if (!binding) return;
  event.preventDefault();
  const internal = internalCommands[binding.command];
  if (internal) {
    internal();
    return;
  }
  try {
    commands.execute(binding.command);
  } catch (error) {
    store.log("error", `Polecenie ${binding.command} nie powiodło się: ${String(error)}`);
  }
}

const pluginList = computed(() => activePlugins.value.join(", "));

const activePluginsList = computed(() => host.loaded());
const views = computed(() => panels.forSlot("center"));
const gridStyle = computed(() => ({
  gridTemplateColumns: `${layout.left}px minmax(0, 1fr) ${layout.right}px`
}));
const bottomStyle = computed(() => ({ flex: `0 0 ${layout.bottom}px` }));

function focusPanel(id: string): void {
  const panel = panels.list().find((entry) => entry.id === id);
  if (!panel) {
    store.log("warn", `Panel ${id} nie jest zarejestrowany`);
    return;
  }
  store.log("info", `Panel ${panel.title} aktywny`);
}

let frameHandle = 0;
let lastFrame = 0;
let frameCount = 0;

function tick(time: number): void {
  frameCount += 1;
  if (lastFrame === 0) lastFrame = time;
  if (time - lastFrame >= 500) {
    fps.value = Math.round((frameCount * 1000) / (time - lastFrame));
    frameCount = 0;
    lastFrame = time;
  }
  frameHandle = requestAnimationFrame(tick);
}

onMounted(async () => {
  const restored = loadScene();
  if (restored) {
    store.loadScene(restored);
    store.state.past.length = 0;
    store.state.future.length = 0;
    store.log("info", `Wczytano scenę ${restored.name}`);
  }
  for (const plugin of props.plugins) {
    try {
      await host.activate(plugin);
      activePlugins.value.push(plugin.id);
    } catch (error) {
      store.log("error", `Plugin ${plugin.id}: ${String(error)}`);
    }
  }
  window.addEventListener("keydown", onKeydown);
  frameHandle = requestAnimationFrame(tick);
  ready.value = true;
  store.log("success", `B2D Studio ${api.version} uruchomione`);
});

onBeforeUnmount(() => {
  window.removeEventListener("keydown", onKeydown);
  cancelAnimationFrame(frameHandle);
  for (const id of [...activePlugins.value]) host.deactivate(id);
});
</script>

<template>
  <div class="studio">
    <Toolbar
      :commands="commands"
      :on-layout="(value) => { layout.layout = value; }"
      :on-focus="focusPanel"
      :on-reset-layout="resetLayout"
      :playing="playing"
      @play="playing = !playing"
      @pause="playing = false"
      @step="store.log('info', 'Krok symulacji')"
    />
    <main v-if="ready" class="studio-body" :style="gridStyle">
      <section class="dock-column" data-slot="left">
        <div class="dock-stack">
          <PanelSlot slot="left" :registry="panels" :plugins="activePluginsList" />
        </div>
        <span class="resize-handle resize-x" title="Zmień szerokość" @pointerdown="beginResize($event, 'x', 'left')" />
      </section>
      <section class="dock-column" data-slot="center">
        <ViewArea :views="views" :layout="layout.layout" />
        <div class="bottom-dock" :style="bottomStyle">
          <PanelSlot slot="bottom" :registry="panels" :plugins="activePluginsList" />
        </div>
      </section>
      <section class="dock-column" data-slot="right">
        <span class="resize-handle resize-x" title="Zmień szerokość" @pointerdown="beginResize($event, 'x', 'right')" />
        <div class="dock-stack">
          <PanelSlot slot="right" :registry="panels" :plugins="activePluginsList" />
        </div>
      </section>
    </main>
    <div v-else class="studio-loading">Uruchamianie edytora…</div>
    <StatusBar :plugins="pluginList" :playing="playing" :fps="fps" />
    <QuickOpen v-if="quickOpen" :commands="commands" @close="quickOpen = false" />
  </div>
</template>
