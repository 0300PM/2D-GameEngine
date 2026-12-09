<script setup lang="ts">
import { computed, nextTick, onMounted, ref } from "vue";
import type { CommandRegistry } from "@b2d/editor-core";

const props = defineProps<{ commands: CommandRegistry }>();
const emit = defineEmits<{ close: [] }>();
const query = ref("");
const input = ref<HTMLInputElement | null>(null);

const results = computed(() => {
  const needle = query.value.trim().toLowerCase();
  const all = props.commands.list();
  return needle.length === 0 ? all : all.filter((command) => `${command.title} ${command.id}`.toLowerCase().includes(needle));
});

function run(id: string): void {
  props.commands.execute(id);
  emit("close");
}

onMounted(async () => {
  await nextTick();
  input.value?.focus();
});
</script>

<template>
  <div class="palette-backdrop" @click.self="emit('close')">
    <div class="palette">
      <input
        ref="input"
        v-model="query"
        class="input palette-input"
        placeholder="Wpisz nazwę polecenia…"
        @keydown.esc="emit('close')"
      />
      <ul class="palette-list">
        <li v-for="command in results" :key="command.id">
          <button class="palette-item" @click="run(command.id)">
            <span>{{ command.title }}</span>
            <span class="badge">{{ command.shortcut ?? command.category ?? "" }}</span>
          </button>
        </li>
      </ul>
      <p v-if="results.length === 0" class="empty">Brak wyników</p>
    </div>
  </div>
</template>
