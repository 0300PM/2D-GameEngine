<script setup lang="ts">
import { onBeforeUnmount, onMounted, ref, watch } from "vue";
import { drawScene, hitTest, screenToWorld, store, type Entity, type Vec2 } from "@b2d/editor-core";

const canvas = ref<HTMLCanvasElement | null>(null);
const wrap = ref<HTMLElement | null>(null);
const zoom = ref(1);
const camera = ref<Vec2>({ x: 0, y: 0 });
const pointer = ref<Vec2 | null>(null);
const dragging = ref<{ entity: Entity; offset: Vec2 } | null>(null);
const panning = ref<{ start: Vec2; origin: Vec2 } | null>(null);
let frame = 0;
let observer: ResizeObserver | null = null;

const tools = [
  { id: "select", label: "Zaznacz" },
  { id: "move", label: "Przesuń" },
  { id: "rotate", label: "Obróć" },
  { id: "scale", label: "Skaluj" }
] as const;

function schedule(): void {
  if (frame !== 0) return;
  frame = requestAnimationFrame(() => {
    frame = 0;
    draw();
  });
}

function draw(): void {
  const element = canvas.value;
  if (!element) return;
  const context = element.getContext("2d");
  if (!context) return;
  const ratio = window.devicePixelRatio || 1;
  const width = Math.max(1, Math.floor(element.clientWidth * ratio));
  const height = Math.max(1, Math.floor(element.clientHeight * ratio));
  if (element.width !== width || element.height !== height) {
    element.width = width;
    element.height = height;
  }
  context.setTransform(ratio, 0, 0, ratio, 0, 0);
  drawScene(context, { camera: camera.value, zoom: zoom.value }, {
    gridSize: Math.max(4, store.state.snap),
    showGrid: store.state.gridVisible,
    showBounds: true
  });
  zoom.value = zoom.value;
}

function localPoint(event: MouseEvent): Vec2 {
  const element = canvas.value;
  if (!element) return { x: 0, y: 0 };
  const rect = element.getBoundingClientRect();
  return { x: event.clientX - rect.left, y: event.clientY - rect.top };
}

function worldPoint(event: MouseEvent): Vec2 {
  const element = canvas.value;
  const rect = element?.getBoundingClientRect();
  return screenToWorld(
    { position: camera.value, zoom: zoom.value, viewport: { width: rect?.width ?? 1, height: rect?.height ?? 1 } },
    localPoint(event)
  );
}

function snap(value: number): number {
  const step = store.state.settings.snapToGrid ? Math.max(1, store.state.snap) : 1;
  return Math.round(value / step) * step;
}

function onPointerDown(event: MouseEvent): void {
  const world = worldPoint(event);
  if (event.button === 1 || event.button === 2 || event.altKey) {
    panning.value = { start: localPoint(event), origin: { ...camera.value } };
    return;
  }
  const hit = hitTest(store.state.scene, world);
  if (!hit) {
    store.clearSelection();
    return;
  }
  store.select([hit.id], event.shiftKey);
  dragging.value = {
    entity: hit,
    offset: { x: world.x - hit.transform.position.x, y: world.y - hit.transform.position.y }
  };
}

function onPointerMove(event: MouseEvent): void {
  pointer.value = worldPoint(event);
  if (panning.value) {
    const current = localPoint(event);
    camera.value = {
      x: panning.value.origin.x - (current.x - panning.value.start.x) / zoom.value,
      y: panning.value.origin.y - (current.y - panning.value.start.y) / zoom.value
    };
    schedule();
    return;
  }
  const drag = dragging.value;
  if (!drag) return;
  const world = worldPoint(event);
  const tool = store.state.transformTool;
  store.updateEntity(drag.entity.id, (entity) => {
    if (tool === "rotate") {
      entity.transform.rotation = Math.atan2(world.y - entity.transform.position.y, world.x - entity.transform.position.x);
      return;
    }
    if (tool === "scale") {
      const dx = Math.abs(world.x - entity.transform.position.x) / 32;
      const dy = Math.abs(world.y - entity.transform.position.y) / 32;
      entity.transform.scale.x = Math.max(0.1, Number(dx.toFixed(2)));
      entity.transform.scale.y = Math.max(0.1, Number(dy.toFixed(2)));
      return;
    }
    entity.transform.position.x = snap(world.x - drag.offset.x);
    entity.transform.position.y = snap(world.y - drag.offset.y);
  });
  schedule();
}

function onPointerUp(): void {
  if (dragging.value) store.log("info", `Przesunięto ${dragging.value.entity.name}`);
  dragging.value = null;
  panning.value = null;
}

function onWheel(event: WheelEvent): void {
  event.preventDefault();
  const before = worldPoint(event);
  const factor = event.deltaY < 0 ? 1.1 : 1 / 1.1;
  zoom.value = Math.min(6, Math.max(0.15, zoom.value * factor));
  const after = worldPoint(event);
  camera.value = {
    x: camera.value.x + (before.x - after.x),
    y: camera.value.y + (before.y - after.y)
  };
  schedule();
}

function fit(): void {
  const entities = store.state.scene.entities;
  const element = canvas.value;
  if (entities.length === 0 || !element) {
    camera.value = { x: 0, y: 0 };
    zoom.value = 1;
    schedule();
    return;
  }
  const xs = entities.map((entity) => entity.transform.position.x);
  const ys = entities.map((entity) => entity.transform.position.y);
  const minX = Math.min(...xs) - 100;
  const maxX = Math.max(...xs) + 100;
  const minY = Math.min(...ys) - 100;
  const maxY = Math.max(...ys) + 100;
  camera.value = { x: (minX + maxX) / 2, y: (minY + maxY) / 2 };
  zoom.value = Math.max(0.15, Math.min(4, Math.min(element.clientWidth / (maxX - minX), element.clientHeight / (maxY - minY))));
  schedule();
}

function resetView(): void {
  camera.value = { x: 0, y: 0 };
  zoom.value = 1;
  schedule();
}

onMounted(() => {
  observer = new ResizeObserver(() => schedule());
  if (wrap.value) observer.observe(wrap.value);
  window.addEventListener("mouseup", onPointerUp);
  schedule();
});

onBeforeUnmount(() => {
  observer?.disconnect();
  window.removeEventListener("mouseup", onPointerUp);
  if (frame !== 0) cancelAnimationFrame(frame);
});

watch(() => store.state.scene, schedule, { deep: true });
watch(() => store.state.selection, schedule, { deep: true });
watch(() => store.state.gridVisible, schedule);
</script>

<template>
  <div class="viewport-root">
    <div class="tabs">
      <button
        v-for="tool in tools"
        :key="tool.id"
        class="btn"
        :aria-pressed="store.state.transformTool === tool.id"
        @click="store.state.transformTool = tool.id"
      >
        {{ tool.label }}
      </button>
      <span class="spacer" />
      <button class="btn" :aria-pressed="store.state.gridVisible" @click="store.state.gridVisible = !store.state.gridVisible">
        Siatka
      </button>
      <button class="btn" @click="fit">Dopasuj</button>
      <button class="btn" @click="resetView">Reset</button>
      <span class="badge">{{ Math.round(zoom * 100) }}%</span>
    </div>
    <div ref="wrap" class="viewport-wrap">
      <canvas
        ref="canvas"
        class="viewport-canvas"
        @mousedown="onPointerDown"
        @mousemove="onPointerMove"
        @wheel="onWheel"
        @contextmenu.prevent
      />
      <div class="viewport-hud">
        <span v-if="pointer">X {{ pointer.x.toFixed(0) }} · Y {{ pointer.y.toFixed(0) }}</span>
        <span v-else>Kółko = zoom · Alt/przeciąganie = panoramowanie</span>
      </div>
    </div>
  </div>
</template>
