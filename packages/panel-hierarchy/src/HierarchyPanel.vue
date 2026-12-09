<script setup lang="ts">
import { computed, nextTick, ref, watch } from "vue";
import { hierarchyOrder, store, type Entity } from "@b2d/editor-core";

const rows = computed(() => hierarchyOrder(store.state.scene));
const filter = ref("");
const renaming = ref<number | null>(null);
const renameValue = ref("");
const renameInput = ref<HTMLInputElement | null>(null);

const visible = computed(() => {
  const needle = filter.value.trim().toLowerCase();
  if (needle.length === 0) return rows.value;
  return rows.value.filter((row) => row.entity.name.toLowerCase().includes(needle));
});

watch(renaming, async (id) => {
  if (id === null) return;
  await nextTick();
  renameInput.value?.focus();
  renameInput.value?.select();
});

function create(): void {
  const entity = store.createEntity(`Obiekt ${store.state.scene.entities.length + 1}`);
  store.log("info", `Dodano obiekt ${entity.name}`);
}

function duplicate(): void {
  const copies = store.duplicateSelection();
  if (copies.length > 0) store.log("info", `Zduplikowano ${copies.length} obiekt(y)`);
}

function remove(): void {
  const count = store.deleteEntities([...store.state.selection]);
  if (count > 0) store.log("warn", `Usunięto ${count} obiekt(y)`);
}

function select(entity: Entity, event: MouseEvent): void {
  if (event.shiftKey || event.ctrlKey) store.toggleSelection(entity.id);
  else store.select([entity.id]);
}

function startRename(entity: Entity): void {
  renaming.value = entity.id;
  renameValue.value = entity.name;
}

function commitRename(): void {
  const id = renaming.value;
  if (id === null) return;
  const name = renameValue.value.trim();
  if (name.length > 0) {
    store.pushHistory();
    store.updateEntity(id, (entity) => {
      entity.name = name;
    });
  }
  renaming.value = null;
}
</script>

<template>
  <section class="panel">
    <header class="panel-head">
      <span>Hierarchia</span>
      <span class="panel-tools">
        <button class="icon-btn" title="Nowy obiekt" @click="create">+</button>
        <button class="icon-btn" title="Duplikuj" @click="duplicate">⧉</button>
        <button class="icon-btn" title="Usuń" @click="remove">−</button>
      </span>
    </header>
    <div class="panel-body">
      <input v-model="filter" class="input" type="search" placeholder="Filtruj obiekty…" />
    </div>
    <div class="panel-scroll">
      <p v-if="visible.length === 0" class="empty">Brak obiektów w scenie</p>
      <ul v-else class="list">
        <li v-for="row in visible" :key="row.entity.id">
          <div
            class="list-item"
            :aria-selected="store.state.selection.includes(row.entity.id)"
            :style="{ paddingLeft: `${6 + row.depth * 14}px` }"
            @click="select(row.entity, $event)"
            @dblclick="startRename(row.entity)"
          >
            <span class="dot" :data-active="row.entity.active" />
            <input
              v-if="renaming === row.entity.id"
              ref="renameInput"
              v-model="renameValue"
              class="input input-inline"
              @click.stop
              @keydown.enter="commitRename"
              @keydown.esc="renaming = null"
              @blur="commitRename"
            />
            <span v-else class="label">{{ row.entity.name }}</span>
          </div>
        </li>
      </ul>
    </div>
  </section>
</template>
