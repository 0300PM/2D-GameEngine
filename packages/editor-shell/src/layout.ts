import { reactive, watch } from "vue";
import type { PanelSlot } from "@b2d/editor-core";

export type DockLayoutName = "single" | "split" | "quad";

export interface LayoutState {
  left: number;
  right: number;
  bottom: number;
  layout: DockLayoutName;
  order: Record<PanelSlot, string[]>;
  collapsed: PanelSlot[];
}

const STORAGE_KEY = "b2d.studio.layout";

const defaults = (): LayoutState => ({
  left: 240,
  right: 300,
  bottom: 200,
  layout: "split",
  order: { left: [], center: [], right: [], bottom: [] },
  collapsed: []
});

function clamp(value: number, min: number, max: number): number {
  return Math.min(max, Math.max(min, value));
}

function read(): LayoutState {
  const base = defaults();
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return base;
    const parsed = JSON.parse(raw) as Partial<LayoutState>;
    return {
      left: clamp(Number(parsed.left ?? base.left), 160, 520),
      right: clamp(Number(parsed.right ?? base.right), 180, 620),
      bottom: clamp(Number(parsed.bottom ?? base.bottom), 90, 560),
      layout: parsed.layout === "single" || parsed.layout === "quad" ? parsed.layout : "split",
      order: {
        left: parsed.order?.left ?? [],
        center: parsed.order?.center ?? [],
        right: parsed.order?.right ?? [],
        bottom: parsed.order?.bottom ?? []
      },
      collapsed: parsed.collapsed ?? []
    };
  } catch {
    return base;
  }
}

export const layout = reactive<LayoutState>(read());

watch(
  layout,
  (value) => {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(value));
    } catch {
      return;
    }
  },
  { deep: true }
);

export function resetLayout(): void {
  Object.assign(layout, defaults());
}

export function setColumnWidth(side: "left" | "right", width: number): void {
  layout[side] = side === "left" ? clamp(width, 160, 520) : clamp(width, 180, 620);
}

export function setBottomHeight(height: number): void {
  layout.bottom = clamp(height, 90, 560);
}

export function movePanel(panelId: string, from: PanelSlot, to: PanelSlot, index = Number.MAX_SAFE_INTEGER): void {
  if (from === to) return;
  const list = layout.order[to];
  layout.order[from] = layout.order[from].filter((id) => id !== panelId);
  list.splice(Math.min(index, list.length), 0, panelId);
}

export function orderPanels<T extends { id: string; slot: PanelSlot }>(slot: PanelSlot, panels: T[]): T[] {
  const order = layout.order[slot];
  if (order.length === 0) return panels;
  const known = panels.filter((panel) => order.includes(panel.id));
  const rest = panels.filter((panel) => !order.includes(panel.id));
  return [...known.sort((a, b) => order.indexOf(a.id) - order.indexOf(b.id)), ...rest];
}

export function toggleCollapsed(slot: PanelSlot): void {
  layout.collapsed = layout.collapsed.includes(slot)
    ? layout.collapsed.filter((entry: PanelSlot) => entry !== slot)
    : [...layout.collapsed, slot];
}

export function isCollapsed(slot: PanelSlot): boolean {
  return layout.collapsed.includes(slot);
}

export function beginResize(
  event: PointerEvent,
  axis: "x" | "y",
  side: "left" | "right" | "bottom"
): void {
  event.preventDefault();
  const startX = event.clientX;
  const startY = event.clientY;
  const startLeft = layout.left;
  const startRight = layout.right;
  const startBottom = layout.bottom;
  const handle = event.currentTarget as HTMLElement;
  handle.setPointerCapture(event.pointerId);
  document.body.classList.add(axis === "x" ? "resizing-x" : "resizing-y");

  const onMove = (move: PointerEvent): void => {
    if (side === "left") setColumnWidth("left", startLeft + (move.clientX - startX));
    else if (side === "right") setColumnWidth("right", startRight - (move.clientX - startX));
    else setBottomHeight(startBottom - (move.clientY - startY));
  };

  const onUp = (): void => {
    document.body.classList.remove("resizing-x", "resizing-y");
    handle.removeEventListener("pointermove", onMove);
    handle.removeEventListener("pointerup", onUp);
    handle.removeEventListener("pointercancel", onUp);
  };

  handle.addEventListener("pointermove", onMove);
  handle.addEventListener("pointerup", onUp);
  handle.addEventListener("pointercancel", onUp);
}
