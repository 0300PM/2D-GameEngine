<script setup lang="ts">
import { computed } from "vue";
import { store } from "@b2d/editor-core";

const props = defineProps<{ plugins: string }>();
const selection = computed(() => store.state.selection.length);
</script>

<template>
  <footer class="status">
    <span>Gotowe</span>
    <span>{{ store.state.scene.name }}</span>
    <span>{{ store.entityCount.value }} obiektów</span>
    <span>zaznaczono {{ selection }}</span>
    <span class="spacer" />
    <span>{{ props.plugins }}</span>
    <span>v1.0.0</span>
  </footer>
</template>
