<script setup lang="ts">
import { computed, nextTick, ref, watch } from "vue";
import { store } from "@b2d/editor-core";

const level = ref<"all" | "info" | "warn" | "error" | "success">("all");
const list = ref<HTMLElement | null>(null);
const entries = computed(() =>
  level.value === "all" ? store.state.console : store.state.console.filter((entry) => entry.level === level.value)
);
const counts = computed(() => ({
  info: store.state.console.filter((entry) => entry.level === "info").length,
  warn: store.state.console.filter((entry) => entry.level === "warn").length,
  error: store.state.console.filter((entry) => entry.level === "error").length
}));

watch(entries, async () => {
  await nextTick();
  if (list.value) list.value.scrollTop = list.value.scrollHeight;
});

function format(time: number): string {
  return new Date(time).toLocaleTimeString("pl-PL", { hour12: false });
}
</script>

<template>
  <section class="panel panel-grow">
    <header class="panel-head">
      <span>Konsola</span>
      <span class="panel-tools">
        <button class="btn btn-sm" :aria-pressed="level === 'all'" @click="level = 'all'">Wszystko</button>
        <button class="btn btn-sm" :aria-pressed="level === 'warn'" @click="level = 'warn'">Ostrzeżenia {{ counts.warn }}</button>
        <button class="btn btn-sm" :aria-pressed="level === 'error'" @click="level = 'error'">Błędy {{ counts.error }}</button>
        <button class="btn btn-sm" @click="store.clearConsole()">Wyczyść</button>
      </span>
    </header>
    <div ref="list" class="console-list">
      <p v-if="entries.length === 0" class="empty">Brak wpisów</p>
      <div v-for="(entry, index) in entries" :key="index" class="console-line" :data-level="entry.level">
        <span class="console-time">{{ format(entry.time) }}</span>
        <span>{{ entry.message }}</span>
      </div>
    </div>
  </section>
</template>
