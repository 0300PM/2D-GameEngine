<script setup lang="ts">
import { EditorShell } from "@b2d/editor-shell";
import type { EditorPlugin } from "@b2d/editor-core";

defineProps<{ plugins: EditorPlugin[] }>();
</script>

<template>
  <EditorShell :plugins="plugins" version="1.0.0" />
</template>
