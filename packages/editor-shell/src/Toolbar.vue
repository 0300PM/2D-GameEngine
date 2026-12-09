<script setup lang="ts">
import { store, type CommandRegistry } from "@b2d/editor-core";

const props = defineProps<{ commands: CommandRegistry }>();

function run(id: string): void {
  try {
    props.commands.execute(id);
  } catch (error) {
    store.log("error", String(error));
  }
}

function undo(): void {
  if (store.undo()) store.log("info", "Cofnięto zmianę");
}

function redo(): void {
  if (store.redo()) store.log("info", "Ponowiono zmianę");
}

function save(): void {
  try {
    localStorage.setItem("b2d.studio.scene", JSON.stringify(store.state.scene, null, 2));
    store.log("success", "Scena zapisana");
  } catch (error) {
    store.log("error", `Zapis nie powiódł się: ${String(error)}`);
  }
}
</script>

<template>
  <header class="toolbar">
    <span class="brand">B2D <span>STUDIO</span></span>
    <span class="divider" />
    <button class="btn" title="Cofnij (Ctrl+Z)" :disabled="!store.canUndo.value" @click="undo">↶</button>
    <button class="btn" title="Ponów (Ctrl+Shift+Z)" :disabled="!store.canRedo.value" @click="redo">↷</button>
    <span class="divider" />
    <button class="btn" title="Nowy obiekt (Ctrl+N)" @click="run('hierarchy.create')">+ Obiekt</button>
    <button class="btn" title="Duplikuj (Ctrl+D)" @click="run('hierarchy.duplicate')">Duplikuj</button>
    <button class="btn" title="Usuń (Delete)" @click="run('hierarchy.delete')">Usuń</button>
    <span class="divider" />
    <button class="btn" title="Zapisz scenę (Ctrl+S)" @click="save">Zapisz</button>
    <span class="spacer" />
    <span class="badge">{{ store.entityCount.value }} obiektów</span>
    <span class="badge">{{ Math.round(store.state.zoom * 100) }}%</span>
  </header>
</template>
