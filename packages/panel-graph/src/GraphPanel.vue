<script setup lang="ts">
import { computed, ref } from "vue";
import { store, type GraphNode } from "@b2d/editor-core";

const drag = ref<{ id: string; offsetX: number; offsetY: number } | null>(null);
const selected = ref<string | null>(null);
const linkFrom = ref<{ node: string; port: string } | null>(null);

const nodes = computed(() => store.state.graph.nodes);
const links = computed(() => store.state.graph.links);

function addNode(): void {
  const index = nodes.value.length + 1;
  store.state.graph.nodes.push({
    id: `node-${Date.now()}`,
    type: "action",
    title: `Węzeł ${index}`,
    x: 40 + ((index * 37) % 240),
    y: 40 + ((index * 53) % 200),
    inputs: ["wejście"],
    outputs: ["wyjście"],
    properties: {}
  });
  store.log("info", `Dodano węzeł ${index}`);
}

function removeSelected(): void {
  const id = selected.value;
  if (!id) return;
  store.state.graph.nodes = nodes.value.filter((node) => node.id !== id);
  store.state.graph.links = links.value.filter((link) => link.fromNode !== id && link.toNode !== id);
  selected.value = null;
}

function startDrag(node: GraphNode, event: MouseEvent): void {
  selected.value = node.id;
  drag.value = { id: node.id, offsetX: event.offsetX, offsetY: event.offsetY };
  window.addEventListener("mousemove", onMove);
  window.addEventListener("mouseup", stopDrag, { once: true });
}

function onMove(event: MouseEvent): void {
  const state = drag.value;
  if (!state) return;
  const node = nodes.value.find((candidate) => candidate.id === state.id);
  if (!node) return;
  const parent = (event.target as HTMLElement | null)?.closest(".graph-canvas");
  const rect = parent?.getBoundingClientRect();
  node.x = Math.max(0, event.clientX - (rect?.left ?? 0) - state.offsetX);
  node.y = Math.max(0, event.clientY - (rect?.top ?? 0) - state.offsetY);
}

function stopDrag(): void {
  drag.value = null;
  window.removeEventListener("mousemove", onMove);
}

function pickPort(node: GraphNode, port: string): void {
  const from = linkFrom.value;
  if (!from) {
    linkFrom.value = { node: node.id, port };
    return;
  }
  if (from.node === node.id) {
    linkFrom.value = null;
    return;
  }
  const exists = links.value.some(
    (link) => link.fromNode === from.node && link.fromPort === from.port && link.toNode === node.id && link.toPort === port
  );
  if (!exists) {
    store.state.graph.links.push({ fromNode: from.node, fromPort: from.port, toNode: node.id, toPort: port });
  }
  linkFrom.value = null;
}

function linkPath(index: number): string {
  const link = links.value[index];
  const from = nodes.value.find((node) => node.id === link.fromNode);
  const to = nodes.value.find((node) => node.id === link.toNode);
  if (!from || !to) return "";
  const x1 = from.x + 168;
  const y1 = from.y + 46;
  const x2 = to.x;
  const y2 = to.y + 46;
  const mid = (x1 + x2) / 2;
  return `M ${x1} ${y1} C ${mid} ${y1}, ${mid} ${y2}, ${x2} ${y2}`;
}
</script>

<template>
  <div class="graph-root">
    <div class="tabs">
      <button class="btn" @click="addNode">+ Węzeł</button>
      <button class="btn" :disabled="selected === null" @click="removeSelected">Usuń węzeł</button>
      <span class="spacer" />
      <span class="badge">{{ nodes.length }} węzłów · {{ links.length }} połączeń</span>
    </div>
    <div class="graph-canvas">
      <svg class="graph-links">
        <path v-for="(_link, index) in links" :key="index" :d="linkPath(index)" />
      </svg>
      <div
        v-for="node in nodes"
        :key="node.id"
        class="graph-node"
        :data-selected="selected === node.id"
        :style="{ left: `${node.x}px`, top: `${node.y}px` }"
        @mousedown.stop="startDrag(node, $event)"
      >
        <div class="graph-node-head">{{ node.title }}</div>
        <div class="graph-node-body">
          <div class="graph-port" v-for="port in node.inputs" :key="`in-${port}`" @click.stop="pickPort(node, port)">
            <span class="port-dot port-in" />{{ port }}
          </div>
          <div class="graph-port graph-port-out" v-for="port in node.outputs" :key="`out-${port}`" @click.stop="pickPort(node, port)">
            {{ port }}<span class="port-dot port-out" />
          </div>
        </div>
      </div>
      <p v-if="nodes.length === 0" class="empty">Pusty graf — dodaj węzeł, aby zacząć</p>
    </div>
  </div>
</template>
