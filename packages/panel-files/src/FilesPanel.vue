<script setup lang="ts">
import { computed, ref } from "vue";
import { store, type ProjectFile } from "@b2d/editor-core";

const query = ref("");

const visible = computed(() => {
  const needle = query.value.trim().toLowerCase();
  if (needle.length === 0) return store.state.files;
  return store.state.files.filter((file) => file.path.toLowerCase().includes(needle));
});

function add(): void {
  const index = store.state.files.length + 1;
  const file: ProjectFile = {
    path: `assets/asset-${index}.png`,
    kind: "image",
    bytes: 1024 * index,
    modified: Date.now(),
    dirty: false
  };
  store.state.files.push(file);
  store.log("info", `Dodano plik ${file.path}`);
}

function remove(path: string): void {
  store.state.files = store.state.files.filter((file) => file.path !== path);
  store.log("warn", `Usunięto ${path}`);
}

function formatBytes(bytes: number): string {
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
  return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
}
</script>

<template>
  <section class="panel panel-grow">
    <header class="panel-head">
      <span>Pliki</span>
      <span class="panel-tools">
        <button class="icon-btn" title="Dodaj plik" @click="add">+</button>
      </span>
    </header>
    <div class="panel-body">
      <input v-model="query" class="input" type="search" placeholder="Szukaj pliku…" />
    </div>
    <div class="panel-scroll">
      <p v-if="visible.length === 0" class="empty">Brak plików w projekcie</p>
      <div v-for="file in visible" :key="file.path" class="file-row">
        <span class="file-kind">{{ file.kind }}</span>
        <span class="file-path">{{ file.path }}</span>
        <span class="file-size">{{ formatBytes(file.bytes) }}</span>
        <button class="icon-btn" title="Usuń z projektu" @click="remove(file.path)">×</button>
      </div>
    </div>
  </section>
</template>
