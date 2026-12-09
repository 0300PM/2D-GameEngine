import { store } from "./store";
import type { Entity, Vec2 } from "./types";

export interface ViewState {
  camera: Vec2;
  zoom: number;
}

export interface RenderOptions {
  gridSize: number;
  showGrid: boolean;
  showBounds: boolean;
}

const canvasColor = "#0d1016";
const gridColor = "#171d27";
const axisColor = "#28323f";
const selectionColor = "#4b9fff";

export function drawScene(context: CanvasRenderingContext2D, view: ViewState, options: RenderOptions): void {
  const state = store.state;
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

  const running = new Set(state.scripts.filter((script) => script.entity !== null && script.state === "running").map((script) => script.entity));

  for (const entity of [...state.scene.entities].sort((a, b) => a.id - b.id)) {
    if (!entity.visible) continue;
    drawEntity(context, entity, state.selection.includes(entity.id), options.showBounds, running.has(entity.name));
  }

  context.restore();
}

function drawEntity(
  context: CanvasRenderingContext2D,
  entity: Entity,
  selected: boolean,
  showBounds: boolean,
  hasRunningScript: boolean
): void {
  const { position, rotation, scale } = entity.transform;
  const width = 64 * scale.x;
  const height = 64 * scale.y;
  context.save();
  context.translate(position.x, position.y);
  context.rotate(rotation);
  const sprite = entity.components.find((component) => component.type === "sprite");
  const color = typeof sprite?.color === "string" ? sprite.color : "#2c5fd6";
  context.fillStyle = entity.active ? color : "#333a46";
  context.fillRect(-width / 2, -height / 2, width, height);
  context.strokeStyle = selected ? selectionColor : "#0a0d14";
  context.lineWidth = selected ? 2 : 1;
  context.strokeRect(-width / 2, -height / 2, width, height);
  if (showBounds && entity.components.some((component) => component.type === "collider")) {
    context.strokeStyle = "#f5b942";
    context.setLineDash([4, 3]);
    context.strokeRect(-width / 2, -height / 2, width, height);
    context.setLineDash([]);
  }
  context.restore();

  context.fillStyle = selected ? selectionColor : "#7b8798";
  context.font = "11px ui-monospace, monospace";
  context.textAlign = "center";
  context.fillText(entity.name, position.x, position.y - Math.abs(height) / 2 - 6);

  if (hasRunningScript) {
    context.beginPath();
    context.arc(position.x + Math.abs(width) / 2 + 6, position.y - Math.abs(height) / 2 - 4, 3.5, 0, Math.PI * 2);
    context.fillStyle = "#4ade80";
    context.fill();
  }
}
