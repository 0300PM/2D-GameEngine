<script setup lang="ts">
import type { PanelRegistry, PanelSlot } from "@b2d/editor-core";
import { computed, ref } from "vue";

const props = defineProps<{ slot: PanelSlot; registry: PanelRegistry }>();
const panels = computed(() => props.registry.forSlot(props.slot));
const tabs = computed(() => props.slot === "center" && panels.value.length > 1);
const active = ref(0);

const activeIndex = computed(() => Math.min(active.value, Math.max(0, panels.value.length - 1)));
</script>

<template>
  <div class="slot" :data-slot="slot">
    <template v-if="tabs">
      <nav class="view-tabs">
        <button
          v-for="(panel, index) in panels"
          :key="panel.id"
          class="view-tab"
          :aria-selected="activeIndex === index"
          @click="active = index"
        >
          {{ panel.title }}
        </button>
      </nav>
      <div
        v-for="(panel, index) in panels"
        :key="panel.id"
        class="view-tab-body"
        :hidden="activeIndex !== index"
      >
        <component :is="panel.component" />
      </div>
    </template>
    <template v-else>
      <component :is="panel.component" v-for="panel in panels" :key="panel.id" />
    </template>
    <div v-if="panels.length === 0" class="slot-empty">Brak paneli w tym obszarze</div>
  </div>
</template>
