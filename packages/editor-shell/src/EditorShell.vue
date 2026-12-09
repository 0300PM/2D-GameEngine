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
import QuickOpen from "./QuickOpen.vue";

const props = defineProps<{ plugins: EditorPlugin[]; version?: string }>();

const commands = new CommandRegistry();
const panels = new PanelRegistry();
const quickOpen = ref(false);
const activePlugins = ref<string[]>([]);
const ready = ref(false);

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
  { keys: "g", command: "viewport.toggleGrid" }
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
  ready.value = true;
  store.log("success", `B2D Studio ${api.version} uruchomione`);
});

onBeforeUnmount(() => {
  window.removeEventListener("keydown", onKeydown);
  for (const id of [...activePlugins.value]) host.deactivate(id);
});
</script>

<template>
  <div class="studio">
    <Toolbar :commands="commands" />
    <main v-if="ready" class="studio-body">
      <PanelSlot slot="left" :registry="panels" />
      <PanelSlot slot="center" :registry="panels" />
      <PanelSlot slot="right" :registry="panels" />
      <PanelSlot slot="bottom" :registry="panels" />
    </main>
    <div v-else class="studio-loading">Uruchamianie edytora…</div>
    <StatusBar :plugins="pluginList" />
    <QuickOpen v-if="quickOpen" :commands="commands" @close="quickOpen = false" />
  </div>
</template>
