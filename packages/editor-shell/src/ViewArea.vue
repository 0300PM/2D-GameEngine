<script setup lang="ts">
import { computed, ref } from "vue";
import type { PanelRegistration } from "@b2d/editor-core";

const props = defineProps<{ views: PanelRegistration[]; layout: "single" | "split" | "quad" }>();
const active = ref(0);

const primary = computed(() => props.views[Math.min(active.value, Math.max(0, props.views.length - 1))]);
const secondary = computed(() => props.views[(active.value + 1) % Math.max(1, props.views.length)]);
</script>

<template>
  <div class="view-area">
    <nav class="view-tabs">
      <button
        v-for="(view, index) in views"
        :key="view.id"
        class="view-tab"
        :aria-selected="active === index"
        @click="active = index"
      >
        <span class="view-tab-icon">◈</span>
        {{ view.title }}
        <span class="view-tab-close">×</span>
      </button>
      <span class="spacer" />
      <span class="view-tab-tools">
        <button class="icon-btn" title="Pojedynczy widok">▣</button>
        <button class="icon-btn" title="Podziel w pionie">◫</button>
        <button class="icon-btn" title="Siatka 2×2">⊞</button>
      </span>
    </nav>
    <div class="view-grid" :data-layout="layout">
      <section class="view-cell" data-role="primary">
        <header class="view-cell-head">
          <span class="view-cell-title">{{ primary?.title ?? "Scena" }}</span>
          <span class="spacer" />
          <button class="icon-btn" title="Maksymalizuj">⤢</button>
        </header>
        <component :is="primary.component" v-if="primary" />
      </section>
      <section v-if="layout !== 'single'" class="view-cell" data-role="secondary">
        <header class="view-cell-head">
          <span class="view-cell-title">{{ secondary?.title ?? "Scena" }}</span>
          <span class="spacer" />
          <button class="icon-btn" title="Maksymalizuj">⤢</button>
        </header>
        <component :is="secondary.component" v-if="secondary" />
      </section>
      <template v-if="layout === 'quad'">
        <section class="view-cell">
          <header class="view-cell-head"><span class="view-cell-title">Gra</span><span class="spacer" /></header>
          <component :is="primary.component" v-if="primary" />
        </section>
        <section class="view-cell">
          <header class="view-cell-head"><span class="view-cell-title">Efekt końcowy</span><span class="spacer" /></header>
          <component :is="secondary.component" v-if="secondary" />
        </section>
      </template>
    </div>
  </div>
</template>
