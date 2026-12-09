import type { Entity, EntityId, Scene, Vec2 } from "./types";

export interface Camera {
  position: Vec2;
  zoom: number;
  viewport: { width: number; height: number };
}

export function createCamera(): Camera {
  return { position: { x: 0, y: 0 }, zoom: 1, viewport: { width: 800, height: 600 } };
}

export function screenToWorld(camera: Camera, screen: Vec2): Vec2 {
  return {
    x: (screen.x - camera.viewport.width / 2) / camera.zoom + camera.position.x,
    y: (screen.y - camera.viewport.height / 2) / camera.zoom + camera.position.y
  };
}

export function worldToScreen(camera: Camera, world: Vec2): Vec2 {
  return {
    x: (world.x - camera.position.x) * camera.zoom + camera.viewport.width / 2,
    y: (world.y - camera.position.y) * camera.zoom + camera.viewport.height / 2
  };
}

export function entityHalfSize(entity: Entity): Vec2 {
  return { x: Math.abs(entity.transform.scale.x) * 32, y: Math.abs(entity.transform.scale.y) * 32 };
}

export function hitTest(scene: Scene, world: Vec2): Entity | null {
  for (let index = scene.entities.length - 1; index >= 0; index -= 1) {
    const entity = scene.entities[index];
    if (!entity.visible) continue;
    const half = entityHalfSize(entity);
    if (
      Math.abs(world.x - entity.transform.position.x) <= half.x &&
      Math.abs(world.y - entity.transform.position.y) <= half.y
    ) {
      return entity;
    }
  }
  return null;
}

export function hierarchyOrder(scene: Scene): Array<{ entity: Entity; depth: number }> {
  const children = new Map<EntityId | null, Entity[]>();
  for (const entity of scene.entities) {
    const list = children.get(entity.parent) ?? [];
    list.push(entity);
    children.set(entity.parent, list);
  }
  const result: Array<{ entity: Entity; depth: number }> = [];
  const visit = (parent: EntityId | null, depth: number): void => {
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
    return parsed && Array.isArray(parsed.entities) ? parsed : null;
  } catch {
    return null;
  }
}

const storageKey = "b2d.studio.scene";

export function saveScene(scene: Scene): void {
  localStorage.setItem(storageKey, sceneToJson(scene));
}

export function loadScene(): Scene | null {
  const text = localStorage.getItem(storageKey);
  return text ? sceneFromJson(text) : null;
}
