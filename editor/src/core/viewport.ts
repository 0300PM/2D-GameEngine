import { store } from "./store";
import type { Entity, Vec2 } from "./types";

export interface RenderOptions {
  gridSize: number;
  showGrid: boolean;
  showBounds: boolean;
  playhead: number;
}

export interface ViewState {
  camera: Vec2;
  zoom: number;
  panning: boolean;
  dragging: boolean;
  dragStart: Vec2;
  dragOrigin: Map<number, Vec2>;
  selectionBox: { start: Vec2; end: Vec2 } | null;
}

export function createViewState(): ViewState {
  return {
    camera: { x: 0, y: 0 },
    zoom: 1,
    panning: false,
    dragging: false,
    dragStart: { x: 0, y: 0 },
    dragOrigin: new Map(),
    selectionBox: null
  };
}

const canvasColor = "#0b0e14";
const gridColor = "#171d27";
const selectionColor = "#4cc2ff";
const axisColor = "#3a4a63";

export function drawViewport(
  context: CanvasRenderingContext2D,
  view: ViewState,
  options: RenderOptions
): void {
  const state = store.get();
  const width = context.canvas.clientWidth;
  const height = context.canvas.clientHeight;
  context.fillStyle = canvasColor;
  context.fillRect(0, 0, width, height);

  context.save();
  context.translate(width / 2, height / 2);
  context.scale(view.zoom, view.zoom);
  context.translate(-view.camera.x, -view.camera.y);

  if (options.showGrid) {
    const step = Math.max(4, options.gridSize);
    const left = view.camera.x - width / (2 * view.zoom);
    const right = view.camera.x + width / (2 * view.zoom);
    const top = view.camera.y - height / (2 * view.zoom);
    const bottom = view.camera.y + height / (2 * view.zoom);
    context.lineWidth = 1 / view.zoom;
    context.strokeStyle = gridColor;
    context.beginPath();
    for (let x = Math.floor(left / step) * step; x <= right; x += step) {
      context.moveTo(x, top);
      context.lineTo(x, bottom);
    }
    for (let y = Math.floor(top / step) * step; y <= bottom; y += step) {
      context.moveTo(left, y);
      context.lineTo(right, y);
    }
    context.stroke();
    context.strokeStyle = axisColor;
    context.beginPath();
    context.moveTo(0, top);
    context.lineTo(0, bottom);
    context.moveTo(left, 0);
    context.lineTo(right, 0);
    context.stroke();
  }

  const sorted = [...state.scene.entities].sort((left, right) => left.id - right.id);
  for (const entity of sorted) {
    if (!entity.visible) continue;
    drawEntity(context, entity, state.selection.includes(entity.id), options.showBounds);
  }

  if (view.selectionBox) {
    const { start, end } = view.selectionBox;
    context.strokeStyle = selectionColor;
    context.setLineDash([4 / view.zoom, 3 / view.zoom]);
    context.lineWidth = 1 / view.zoom;
    context.strokeRect(
      Math.min(start.x, end.x),
      Math.min(start.y, end.y),
      Math.abs(end.x - start.x),
      Math.abs(end.y - start.y)
    );
    context.setLineDash([]);
  }

  context.restore();
}

function drawEntity(context: CanvasRenderingContext2D, entity: Entity, selected: boolean, showBounds: boolean): void {
  const { position, rotation, scale } = entity.transform;
  const width = 64 * scale.x;
  const height = 64 * scale.y;
  context.save();
  context.translate(position.x, position.y);
  context.rotate(rotation);
  const sprite = entity.components.find((component) => component.type === "sprite");
  const color = typeof sprite?.color === "string" ? sprite.color : "#2f6fed";
  context.fillStyle = entity.active ? color : "#3a3f4b";
  context.fillRect(-width / 2, -height / 2, width, height);
  context.strokeStyle = selected ? selectionColor : "#0a0d14";
  context.lineWidth = selected ? 2 : 1;
  context.strokeRect(-width / 2, -height / 2, width, height);
  if (showBounds && entity.components.some((component) => component.type === "collider")) {
    context.strokeStyle = "#ffb347";
    context.setLineDash([4, 3]);
    context.strokeRect(-width / 2, -height / 2, width, height);
    context.setLineDash([]);
  }
  context.restore();

  context.fillStyle = selected ? selectionColor : "#8b9bb4";
  context.font = "11px ui-monospace, monospace";
  context.textAlign = "center";
  context.fillText(entity.name, position.x, position.y - height / 2 - 6);
}

export function attachViewportInput(canvas: HTMLCanvasElement, view: ViewState): () => void {
  const toWorld = (clientX: number, clientY: number): Vec2 => {
    const rect = canvas.getBoundingClientRect();
    const x = clientX - rect.left;
    const y = clientY - rect.top;
    return {
      x: (x - rect.width / 2) / view.zoom + view.camera.x,
      y: (y - rect.height / 2) / view.zoom + view.camera.y
    };
  };

  const onWheel = (event: WheelEvent): void => {
    event.preventDefault();
    const before = toWorld(event.clientX, event.clientY);
    const factor = event.deltaY < 0 ? 1.1 : 1 / 1.1;
    view.zoom = Math.min(8, Math.max(0.1, view.zoom * factor));
    const after = toWorld(event.clientX, event.clientY);
    view.camera.x += before.x - after.x;
    view.camera.y += before.y - after.y;
  };

  const onPointerDown = (event: PointerEvent): void => {
    canvas.setPointerCapture(event.pointerId);
    const world = toWorld(event.clientX, event.clientY);
    if (event.button === 1 || (event.button === 0 && event.altKey)) {
      view.panning = true;
      view.dragStart = { x: event.clientX, y: event.clientY };
      return;
    }
    if (event.button !== 0) return;
    const state = store.get();
    const hit = [...state.scene.entities].reverse().find((entity) => {
      if (!entity.visible) return false;
      const halfWidth = Math.abs(entity.transform.scale.x) * 32;
      const halfHeight = Math.abs(entity.transform.scale.y) * 32;
      return (
        Math.abs(world.x - entity.transform.position.x) <= halfWidth &&
        Math.abs(world.y - entity.transform.position.y) <= halfHeight
      );
    });
    if (hit) {
      const additive = event.shiftKey;
      store.select([hit.id], additive);
      view.dragging = true;
      view.dragStart = world;
      view.dragOrigin.clear();
      for (const id of store.get().selection) {
        const entity = store.get().scene.entities.find((candidate) => candidate.id === id);
        if (entity) view.dragOrigin.set(id, { ...entity.transform.position });
      }
      return;
    }
    if (!event.shiftKey) store.clearSelection();
    view.selectionBox = { start: world, end: world };
  };

  const onPointerMove = (event: PointerEvent): void => {
    if (view.panning) {
      const scale = 1 / view.zoom;
      view.camera.x -= (event.clientX - view.dragStart.x) * scale;
      view.camera.y -= (event.clientY - view.dragStart.y) * scale;
      view.dragStart = { x: event.clientX, y: event.clientY };
      return;
    }
    const world = toWorld(event.clientX, event.clientY);
    if (view.dragging) {
      const state = store.get();
      const snap = state.settings.snapToGrid === false ? 0 : state.snap;
      const deltaX = world.x - view.dragStart.x;
      const deltaY = world.y - view.dragStart.y;
      store.batch(() => {
        for (const [id, origin] of view.dragOrigin) {
          store.updateEntity(id, (entity) => {
            const nextX = origin.x + deltaX;
            const nextY = origin.y + deltaY;
            entity.transform.position.x = snap > 0 ? Math.round(nextX / snap) * snap : nextX;
            entity.transform.position.y = snap > 0 ? Math.round(nextY / snap) * snap : nextY;
          });
        }
      });
      return;
    }
    if (view.selectionBox) view.selectionBox.end = world;
  };

  const onPointerUp = (event: PointerEvent): void => {
    canvas.releasePointerCapture(event.pointerId);
    if (view.panning) {
      view.panning = false;
      return;
    }
    if (view.dragging) {
      view.dragging = false;
      view.dragOrigin.clear();
      return;
    }
    if (view.selectionBox) {
      const { start, end } = view.selectionBox;
      const minX = Math.min(start.x, end.x);
      const maxX = Math.max(start.x, end.x);
      const minY = Math.min(start.y, end.y);
      const maxY = Math.max(start.y, end.y);
      const ids = store
        .get()
        .scene.entities.filter((entity) => {
          const position = entity.transform.position;
          return position.x >= minX && position.x <= maxX && position.y >= minY && position.y <= maxY;
        })
        .map((entity) => entity.id);
      if (ids.length > 0) store.select(ids, event.shiftKey);
      view.selectionBox = null;
    }
  };

  canvas.addEventListener("wheel", onWheel, { passive: false });
  canvas.addEventListener("pointerdown", onPointerDown);
  canvas.addEventListener("pointermove", onPointerMove);
  canvas.addEventListener("pointerup", onPointerUp);
  canvas.addEventListener("pointercancel", onPointerUp);

  return () => {
    canvas.removeEventListener("wheel", onWheel);
    canvas.removeEventListener("pointerdown", onPointerDown);
    canvas.removeEventListener("pointermove", onPointerMove);
    canvas.removeEventListener("pointerup", onPointerUp);
    canvas.removeEventListener("pointercancel", onPointerUp);
  };
}
