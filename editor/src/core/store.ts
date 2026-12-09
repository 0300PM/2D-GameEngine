import type {
  BackupEntry,
  BenchmarkSample,
  ConsoleEntry,
  CrashReport,
  Entity,
  EntityId,
  Graph,
  Material,
  ProjectFile,
  Scene,
  ShaderSource,
  TestCaseResult,
  TimelineTrack,
  Vec2,
  VersionCommit
} from "./types";

export interface StoreState {
  projectName: string;
  scene: Scene;
  selection: EntityId[];
  clipboard: Entity[];
  history: { past: string[]; future: string[] };
  files: ProjectFile[];
  materials: Material[];
  shaders: ShaderSource[];
  graph: Graph;
  timeline: TimelineTrack[];
  playhead: number;
  playing: boolean;
  console: ConsoleEntry[];
  benchmarks: BenchmarkSample[];
  tests: TestCaseResult[];
  crashes: CrashReport[];
  versions: VersionCommit[];
  backups: BackupEntry[];
  activeScenePath: string;
  transformTool: "select" | "move" | "rotate" | "scale";
  snap: number;
  gridVisible: boolean;
  camera: Vec2;
  zoom: number;
  settings: Record<string, boolean | number | string>;
}

type Listener = (state: StoreState, changed: string[]) => void;

const emptyScene = (): Scene => ({
  id: "scene-1",
  name: "Untitled",
  entities: [],
  background: "#10131a",
  gravity: { x: 0, y: 980 }
});

const initialState = (): StoreState => ({
  projectName: "Untitled project",
  scene: emptyScene(),
  selection: [],
  clipboard: [],
  history: { past: [], future: [] },
  files: [],
  materials: [],
  shaders: [],
  graph: { nodes: [], links: [] },
  timeline: [],
  playhead: 0,
  playing: false,
  console: [],
  benchmarks: [],
  tests: [],
  crashes: [],
  versions: [],
  backups: [],
  activeScenePath: "",
  transformTool: "select",
  snap: 8,
  gridVisible: true,
  camera: { x: 0, y: 0 },
  zoom: 1,
  settings: { autoSave: true, showGrid: true, snapToGrid: true }
});

let nextEntityId: EntityId = 1;

export class Store {
  private state: StoreState = initialState();
  private listeners = new Set<Listener>();
  private batchDepth = 0;
  private pendingChanged = new Set<string>();

  get(): Readonly<StoreState> {
    return this.state;
  }

  subscribe(listener: Listener): () => void {
    this.listeners.add(listener);
    return () => this.listeners.delete(listener);
  }

  batch<T>(action: () => T): T {
    this.batchDepth += 1;
    try {
      return action();
    } finally {
      this.batchDepth -= 1;
      if (this.batchDepth === 0 && this.pendingChanged.size > 0) {
        const changed = [...this.pendingChanged];
        this.pendingChanged.clear();
        for (const listener of this.listeners) listener(this.state, changed);
      }
    }
  }

  set<K extends keyof StoreState>(key: K, value: StoreState[K]): void {
    if (Object.is(this.state[key], value)) return;
    this.state = { ...this.state, [key]: value };
    this.markChanged(key as string);
  }

  patch(partial: Partial<StoreState>): void {
    const changed: string[] = [];
    const next: StoreState = { ...this.state };
    for (const key of Object.keys(partial) as Array<keyof StoreState>) {
      if (Object.is(this.state[key], partial[key])) continue;
      (next[key] as StoreState[typeof key]) = partial[key] as StoreState[typeof key];
      changed.push(key as string);
    }
    if (changed.length === 0) return;
    this.state = next;
    for (const key of changed) this.markChanged(key);
  }

  reset(): void {
    this.state = initialState();
    nextEntityId = 1;
    this.markChanged("*");
  }

  pushHistory(): void {
    const snapshot = JSON.stringify({ scene: this.state.scene, selection: this.state.selection });
    const past = [...this.state.history.past, snapshot].slice(-200);
    this.set("history", { past, future: [] });
  }

  undo(): boolean {
    const { past, future } = this.state.history;
    if (past.length === 0) return false;
    const snapshot = past[past.length - 1];
    const current = JSON.stringify({ scene: this.state.scene, selection: this.state.selection });
    const restored = JSON.parse(snapshot) as { scene: Scene; selection: EntityId[] };
    this.state = {
      ...this.state,
      scene: restored.scene,
      selection: restored.selection,
      history: { past: past.slice(0, -1), future: [...future, current].slice(-200) }
    };
    this.markChanged("scene");
    this.markChanged("selection");
    this.markChanged("history");
    return true;
  }

  redo(): boolean {
    const { past, future } = this.state.history;
    if (future.length === 0) return false;
    const snapshot = future[future.length - 1];
    const current = JSON.stringify({ scene: this.state.scene, selection: this.state.selection });
    const restored = JSON.parse(snapshot) as { scene: Scene; selection: EntityId[] };
    this.state = {
      ...this.state,
      scene: restored.scene,
      selection: restored.selection,
      history: { past: [...past, current].slice(-200), future: future.slice(0, -1) }
    };
    this.markChanged("scene");
    this.markChanged("selection");
    this.markChanged("history");
    return true;
  }

  createEntity(name = "Entity", position: Vec2 = { x: 0, y: 0 }, parent: EntityId | null = null): Entity {
    const entity: Entity = {
      id: nextEntityId++,
      name,
      parent,
      transform: { position: { ...position }, rotation: 0, scale: { x: 1, y: 1 } },
      components: [],
      tags: [],
      active: true,
      visible: true
    };
    this.pushHistory();
    this.state = {
      ...this.state,
      scene: { ...this.state.scene, entities: [...this.state.scene.entities, entity] },
      selection: [entity.id]
    };
    this.markChanged("scene");
    this.markChanged("selection");
    return entity;
  }

  updateEntity(id: EntityId, mutate: (entity: Entity) => void): boolean {
    const index = this.state.scene.entities.findIndex((entity) => entity.id === id);
    if (index < 0) return false;
    const entities = this.state.scene.entities.slice();
    const copy: Entity = JSON.parse(JSON.stringify(entities[index])) as Entity;
    mutate(copy);
    entities[index] = copy;
    this.state = { ...this.state, scene: { ...this.state.scene, entities } };
    this.markChanged("scene");
    return true;
  }

  deleteEntities(ids: EntityId[]): number {
    if (ids.length === 0) return 0;
    this.pushHistory();
    const removed = new Set(ids);
    const entities = this.state.scene.entities.filter((entity) => !removed.has(entity.id) && !(entity.parent !== null && removed.has(entity.parent)));
    const count = this.state.scene.entities.length - entities.length;
    this.state = {
      ...this.state,
      scene: { ...this.state.scene, entities },
      selection: this.state.selection.filter((id) => !removed.has(id))
    };
    this.markChanged("scene");
    this.markChanged("selection");
    return count;
  }

  duplicateSelection(): Entity[] {
    const copies: Entity[] = [];
    for (const id of this.state.selection) {
      const source = this.state.scene.entities.find((entity) => entity.id === id);
      if (!source) continue;
      const clone: Entity = JSON.parse(JSON.stringify(source)) as Entity;
      clone.id = nextEntityId++;
      clone.name = `${source.name} copy`;
      clone.transform.position.x += 16;
      clone.transform.position.y += 16;
      copies.push(clone);
    }
    if (copies.length === 0) return copies;
    this.pushHistory();
    this.state = {
      ...this.state,
      scene: { ...this.state.scene, entities: [...this.state.scene.entities, ...copies] },
      selection: copies.map((entity) => entity.id)
    };
    this.markChanged("scene");
    this.markChanged("selection");
    return copies;
  }

  copySelection(): void {
    const copies = this.state.scene.entities.filter((entity) => this.state.selection.includes(entity.id));
    this.set("clipboard", JSON.parse(JSON.stringify(copies)) as Entity[]);
  }

  pasteClipboard(): Entity[] {
    const pasted: Entity[] = [];
    for (const source of this.state.clipboard) {
      const clone: Entity = JSON.parse(JSON.stringify(source)) as Entity;
      clone.id = nextEntityId++;
      clone.transform.position.x += 24;
      clone.transform.position.y += 24;
      pasted.push(clone);
    }
    if (pasted.length === 0) return pasted;
    this.pushHistory();
    this.state = {
      ...this.state,
      scene: { ...this.state.scene, entities: [...this.state.scene.entities, ...pasted] },
      selection: pasted.map((entity) => entity.id)
    };
    this.markChanged("scene");
    this.markChanged("selection");
    return pasted;
  }

  select(ids: EntityId[], additive = false): void {
    const next = additive ? Array.from(new Set([...this.state.selection, ...ids])) : ids;
    this.set("selection", next);
  }

  toggleSelection(id: EntityId): void {
    const exists = this.state.selection.includes(id);
    this.set("selection", exists ? this.state.selection.filter((item) => item !== id) : [...this.state.selection, id]);
  }

  clearSelection(): void {
    this.set("selection", []);
  }

  log(level: ConsoleEntry["level"], message: string): void {
    const entry: ConsoleEntry = { level, message, time: Date.now() };
    this.set("console", [...this.state.console, entry].slice(-500));
  }

  clearConsole(): void {
    this.set("console", []);
  }

  markFileDirty(path: string, dirty = true): void {
    this.set(
      "files",
      this.state.files.map((file) => (file.path === path ? { ...file, dirty } : file))
    );
  }

  private markChanged(key: string): void {
    this.pendingChanged.add(key);
    if (this.batchDepth > 0) return;
    const changed = [...this.pendingChanged];
    this.pendingChanged.clear();
    for (const listener of this.listeners) listener(this.state, changed);
  }
}

export const store = new Store();
