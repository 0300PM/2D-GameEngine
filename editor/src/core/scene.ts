import { store } from "./store";
import type { Entity, Scene, Vec2 } from "./types";

export interface Camera {
  position: Vec2;
  zoom: number;
  viewport: { width: number; height: number };
}

export function createCamera(): Camera {
  return { position: { x: 0, y: 0 }, zoom: 1, viewport: { width: 800, height: 600 } };
}

export function worldToScreen(camera: Camera, world: Vec2): Vec2 {
  return {
    x: (world.x - camera.position.x) * camera.zoom + camera.viewport.width / 2,
    y: (world.y - camera.position.y) * camera.zoom + camera.viewport.height / 2
  };
}

export function screenToWorld(camera: Camera, screen: Vec2): Vec2 {
  return {
    x: (screen.x - camera.viewport.width / 2) / camera.zoom + camera.position.x,
    y: (screen.y - camera.viewport.height / 2) / camera.zoom + camera.position.y
  };
}

export function snapValue(value: number, snap: number): number {
  if (snap <= 0) return value;
  return Math.round(value / snap) * snap;
}

export function entityBounds(entity: Entity): { x: number; y: number; width: number; height: number } {
  const width = Math.abs(entity.transform.scale.x) * 64;
  const height = Math.abs(entity.transform.scale.y) * 64;
  return {
    x: entity.transform.position.x - width / 2,
    y: entity.transform.position.y - height / 2,
    width,
    height
  };
}

export function hitTest(scene: Scene, world: Vec2): Entity | null {
  for (let index = scene.entities.length - 1; index >= 0; index -= 1) {
    const entity = scene.entities[index];
    if (!entity.visible) continue;
    const bounds = entityBounds(entity);
    if (world.x >= bounds.x && world.x <= bounds.x + bounds.width && world.y >= bounds.y && world.y <= bounds.y + bounds.height) {
      return entity;
    }
  }
  return null;
}

export function hierarchyOrder(scene: Scene): Array<{ entity: Entity; depth: number }> {
  const result: Array<{ entity: Entity; depth: number }> = [];
  const children = new Map<number | null, Entity[]>();
  for (const entity of scene.entities) {
    const list = children.get(entity.parent) ?? [];
    list.push(entity);
    children.set(entity.parent, list);
  }
  const visit = (parent: number | null, depth: number): void => {
    for (const entity of children.get(parent) ?? []) {
      result.push({ entity, depth });
      visit(entity.id, depth + 1);
    }
  };
  visit(null, 0);
  return result;
}

export function sceneToJson(scene: Scene): string {
  return JSON.stringify(scene, null, 2);
}

export function sceneFromJson(text: string): Scene | null {
  try {
    const parsed = JSON.parse(text) as Scene;
    if (!parsed || !Array.isArray(parsed.entities)) return null;
    return parsed;
  } catch {
    return null;
  }
}

export function saveProject(scene: Scene): void {
  localStorage.setItem("b2d.editor.scene", sceneToJson(scene));
}

export function loadProject(): Scene | null {
  const text = localStorage.getItem("b2d.editor.scene");
  return text ? sceneFromJson(text) : null;
}

export function restoreIntoStore(): boolean {
  const scene = loadProject();
  if (!scene) return false;
  store.set("scene", scene);
  store.log("success", `Wczytano scenę "${scene.name}" (${scene.entities.length} obiektów)`);
  return true;
}
