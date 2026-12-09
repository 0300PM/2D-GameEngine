<script setup lang="ts">
import { computed } from "vue";
import type { EditorPlugin, PanelRegistry, PanelSlot as PanelSlotName } from "@b2d/editor-core";
import { beginResize, isCollapsed, movePanel, orderPanels, toggleCollapsed } from "./layout";

const props = withDefaults(defineProps<{ slot: PanelSlotName; registry: PanelRegistry; plugins?: EditorPlugin[] }>(), { plugins: () => [] });
const active = defineModel<number>("active", { default: 0 });

const panels = computed(() => orderPanels(props.slot, props.registry.forSlot(props.slot)));
const stacked = computed(() => props.slot !== "center" && panels.value.length > 1);
const collapsed = computed(() => isCollapsed(props.slot));
const activeIndex = computed(() => Math.min(active.value, Math.max(0, panels.value.length - 1)));

function onDragStart(event: DragEvent, panelId: string): void {
  event.dataTransfer?.setData("text/b2d-panel", `${panelId}|${props.slot}`);
  if (event.dataTransfer) event.dataTransfer.effectAllowed = "move";
}

function onDrop(event: DragEvent, target: PanelSlotName): void {
  const payload = event.dataTransfer?.getData("text/b2d-panel");
  if (!payload) return;
  const [panelId, from] = payload.split("|");
  if (!panelId || !from) return;
  movePanel(panelId, from as PanelSlotName, target);
}
</script>

<template>
  <div class="slot" :data-slot="slot" @dragover.prevent @drop.prevent="onDrop($event, slot)">
    <template v-if="stacked">
      <nav class="dock-tabs">
        <button
          v-for="(panel, index) in panels"
          :key="panel.id"
          class="dock-tab"
          draggable="true"
          :aria-selected="activeIndex === index"
          @click="active = index"
          @dragstart="onDragStart($event, panel.id)"
        >
          <span class="dock-tab-dot" />
          {{ panel.title }}
        </button>
        <span class="spacer" />
        <button
          class="icon-btn"
          :title="collapsed ? 'Rozwiń panel' : 'Zwiń panel'"
          @click="toggleCollapsed(slot)"
        >
          {{ collapsed ? "▸" : "▾" }}
        </button>
      </nav>
      <div
        v-for="(panel, index) in panels"
        v-show="!collapsed"
        :key="panel.id"
        class="view-tab-body"
        :hidden="activeIndex !== index"
      >
        <component :is="panel.component" :plugins="props.plugins" />
      </div>
    </template>
    <template v-else>
      <div v-show="!collapsed" class="dock-single">
        <component :is="panel.component" v-for="panel in panels" :key="panel.id" :plugins="props.plugins" />
      </div>
    </template>
    <div v-if="panels.length === 0" class="slot-empty">Przeciągnij tutaj zakładkę panelu</div>
    <span
      v-if="slot === 'bottom'"
      class="resize-handle resize-y"
      title="Zmień wysokość"
      @pointerdown="beginResize($event, 'y', 'bottom')"
    />
  </div>
</template>
