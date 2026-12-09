<script setup lang="ts">
import { computed } from "vue";
import { store } from "@b2d/editor-core";

const props = defineProps<{ plugins: string; playing: boolean; fps: number }>();
const selection = computed(() => store.state.selection.length);
</script>

<template>
  <footer class="status">
    <span class="status-item" data-tone="ok">{{ props.playing ? "Symulacja" : "Gotowe" }}</span>
    <span class="status-item">{{ store.state.projectName }}</span>
    <span class="status-item">{{ store.state.scene.name }}</span>
    <span class="status-item">{{ store.entityCount.value }} obiektów</span>
    <span class="status-item">zaznaczono {{ selection }}</span>
    <span class="spacer" />
    <span class="status-item">{{ props.fps }} FPS</span>
    <span class="status-item">{{ Math.round(store.state.zoom * 100) }}%</span>
    <span class="status-item" data-tone="dim">{{ props.plugins }}</span>
    <span class="status-item">v1.0.0</span>
  </footer>
</template>
