import { computed, reactive, readonly } from "vue";
import type {
  AssetItem,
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
  ScriptAsset,
  ScriptDiagnostic,
  ScriptLanguage,
  ShaderSource,
  TestCaseResult,
  TransformTool,
  Vec2,
  VersionCommit
} from "./types";

export interface EditorState {
  projectName: string;
  scene: Scene;
  selection: EntityId[];
  clipboard: Entity[];
  past: string[];
  future: string[];
  files: ProjectFile[];
  materials: Material[];
  assets: AssetItem[];
  shaders: ShaderSource[];
  graph: Graph;
  console: ConsoleEntry[];
  benchmarks: BenchmarkSample[];
  tests: TestCaseResult[];
  crashes: CrashReport[];
  versions: VersionCommit[];
  backups: BackupEntry[];
  scripts: ScriptAsset[];
  scriptFolders: string[];
  scriptDiagnostics: Record<string, ScriptDiagnostic[]>;
  activeScriptId: string | null;
  activeScenePath: string;
  transformTool: TransformTool;
  snap: number;
  gridVisible: boolean;
  zoom: number;
  camera: Vec2;
  settings: { autoSave: boolean; snapToGrid: boolean; showGrid: boolean };
}

const emptyScene = (): Scene => ({
  id: "scene-1",
  name: "Untitled",
  entities: [],
  background: "#0d1016",
  gravity: { x: 0, y: 980 }
});

const createState = (): EditorState => ({
  projectName: "Untitled project",
  scene: emptyScene(),
  selection: [],
  clipboard: [],
  past: [],
  future: [],
  files: [],
  materials: [],
  assets: [],
  shaders: [],
  graph: { nodes: [], links: [] },
  console: [],
  benchmarks: [],
  tests: [],
  crashes: [],
  versions: [],
  backups: [],
  scripts: [],
  scriptFolders: [],
  scriptDiagnostics: {},
  activeScriptId: null,
  activeScenePath: "",
  transformTool: "select",
  snap: 8,
  gridVisible: true,
  zoom: 1,
  camera: { x: 0, y: 0 },
  settings: { autoSave: true, snapToGrid: true, showGrid: true }
});

let nextEntityId = 1;

export class EditorStore {
  readonly state = reactive<EditorState>(createState());

  readonly entityCount = computed(() => this.state.scene.entities.length);
  readonly selected = computed(() => this.state.scene.entities.filter((entity) => this.state.selection.includes(entity.id)));
  readonly canUndo = computed(() => this.state.past.length > 0);
  readonly canRedo = computed(() => this.state.future.length > 0);

  snapshot(): string {
    return JSON.stringify({ scene: this.state.scene, selection: this.state.selection });
  }

  pushHistory(): void {
    this.state.past.push(this.snapshot());
    if (this.state.past.length > 200) this.state.past.shift();
    this.state.future.length = 0;
  }

  undo(): boolean {
    const snapshot = this.state.past.pop();
    if (!snapshot) return false;
    this.state.future.push(this.snapshot());
    this.applySnapshot(snapshot);
    return true;
  }

  redo(): boolean {
    const snapshot = this.state.future.pop();
    if (!snapshot) return false;
    this.state.past.push(this.snapshot());
    this.applySnapshot(snapshot);
    return true;
  }

  reset(): void {
    Object.assign(this.state, createState());
    nextEntityId = 1;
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
    this.state.scene.entities.push(entity);
    this.state.selection = [entity.id];
    return entity;
  }

  updateEntity(id: EntityId, mutate: (entity: Entity) => void): boolean {
    const entity = this.state.scene.entities.find((candidate) => candidate.id === id);
    if (!entity) return false;
    mutate(entity);
    return true;
  }

  deleteEntities(ids: EntityId[]): number {
    if (ids.length === 0) return 0;
    this.pushHistory();
    const removed = new Set(ids);
    const before = this.state.scene.entities.length;
    this.state.scene.entities = this.state.scene.entities.filter(
      (entity) => !removed.has(entity.id) && !(entity.parent !== null && removed.has(entity.parent))
    );
    this.state.selection = this.state.selection.filter((id) => !removed.has(id));
    return before - this.state.scene.entities.length;
  }

  duplicateSelection(): Entity[] {
    const copies = this.selected.value.map((source) => {
      const clone: Entity = JSON.parse(JSON.stringify(source)) as Entity;
      clone.id = nextEntityId++;
      clone.name = `${source.name} copy`;
      clone.transform.position.x += 16;
      clone.transform.position.y += 16;
      return clone;
    });
    if (copies.length === 0) return copies;
    this.pushHistory();
    this.state.scene.entities.push(...copies);
    this.state.selection = copies.map((entity) => entity.id);
    return copies;
  }

  copySelection(): void {
    this.state.clipboard = JSON.parse(JSON.stringify(this.selected.value)) as Entity[];
  }

  pasteClipboard(): Entity[] {
    const pasted = this.state.clipboard.map((source) => {
      const clone: Entity = JSON.parse(JSON.stringify(source)) as Entity;
      clone.id = nextEntityId++;
      clone.transform.position.x += 24;
      clone.transform.position.y += 24;
      return clone;
    });
    if (pasted.length === 0) return pasted;
    this.pushHistory();
    this.state.scene.entities.push(...pasted);
    this.state.selection = pasted.map((entity) => entity.id);
    return pasted;
  }

  select(ids: EntityId[], additive = false): void {
    this.state.selection = additive ? Array.from(new Set([...this.state.selection, ...ids])) : ids;
  }

  toggleSelection(id: EntityId): void {
    this.state.selection = this.state.selection.includes(id)
      ? this.state.selection.filter((candidate) => candidate !== id)
      : [...this.state.selection, id];
  }

  clearSelection(): void {
    this.state.selection = [];
  }

  removeScript(id: string): boolean {
    const before = this.state.scripts.length;
    this.state.scripts = this.state.scripts.filter((script) => script.id !== id);
    delete this.state.scriptDiagnostics[id];
    if (this.state.activeScriptId === id) this.state.activeScriptId = this.state.scripts[0]?.id ?? null;
    return this.state.scripts.length < before;
  }

  updateScript(id: string, mutate: (script: ScriptAsset) => void): boolean {
    const script = this.state.scripts.find((candidate) => candidate.id === id);
    if (!script) return false;
    mutate(script);
    return true;
  }

  scriptsFor(entity: string): ScriptAsset[] {
    return this.state.scripts.filter((script) => script.entity === entity);
  }

  setDiagnostics(id: string, diagnostics: ScriptDiagnostic[]): void {
    this.state.scriptDiagnostics[id] = diagnostics;
    const script = this.state.scripts.find((candidate) => candidate.id === id);
    if (!script) return;
    const errors = diagnostics.filter((diagnostic) => diagnostic.severity === "error");
    script.state = errors.length > 0 ? "failed" : script.enabled ? "loaded" : "disabled";
    script.error = errors[0]?.message ?? "";
  }

  setScriptLanguage(id: string, language: ScriptLanguage, template: string): void {
    this.updateScript(id, (script) => {
      script.language = language;
      script.source = template;
      script.filePath = script.filePath.replace(/\.(lua|cs|cpp|hpp|json)$/, language === "lua" ? ".lua" : language === "csharp" ? ".cs" : language === "native" ? ".cpp" : ".graph.json");
    });
  }

  addAsset(asset: AssetItem): AssetItem {
    this.pushHistory();
    this.state.assets.push(asset);
    this.log("success", `Dodano asset ${asset.name}`);
    return asset;
  }

  removeAsset(id: string): boolean {
    const before = this.state.assets.length;
    this.state.assets = this.state.assets.filter((asset) => asset.id !== id);
    return this.state.assets.length < before;
  }

  updateAsset(id: string, mutate: (asset: AssetItem) => void): boolean {
    const asset = this.state.assets.find((candidate) => candidate.id === id);
    if (!asset) return false;
    mutate(asset);
    return true;
  }

  addMaterial(material: Material): Material {
    this.pushHistory();
    this.state.materials.push(material);
    this.log("success", `Dodano materiał ${material.name}`);
    return material;
  }

  removeMaterial(name: string): boolean {
    const before = this.state.materials.length;
    this.state.materials = this.state.materials.filter((material) => material.name !== name);
    return this.state.materials.length < before;
  }

  addFolder(folder: string): void {
    if (!this.state.scriptFolders.includes(folder)) this.state.scriptFolders.push(folder);
  }

  removeFolder(folder: string): void {
    this.state.scriptFolders = this.state.scriptFolders.filter((entry) => entry !== folder);
    for (const script of this.state.scripts) {
      if (script.folder === folder) script.folder = "";
    }
  }

  renameFolder(from: string, to: string): void {
    if (from === to) return;
    this.state.scriptFolders = this.state.scriptFolders.map((entry) => (entry === from ? to : entry));
    for (const script of this.state.scripts) {
      if (script.folder === from) script.folder = to;
    }
  }

  addScript(asset: ScriptAsset, folder = ""): ScriptAsset {
    asset.folder = folder;
    this.state.scripts.push(asset);
    this.state.activeScriptId = asset.id;
    this.log("info", `Dodano skrypt ${asset.name} (${asset.language})`);
    return asset;
  }

  moveScript(id: string, folder: string): boolean {
    const script = this.state.scripts.find((candidate) => candidate.id === id);
    if (!script) return false;
    script.folder = folder;
    return true;
  }

  renameScript(id: string, name: string): boolean {
    const trimmed = name.trim();
    if (trimmed.length === 0) return false;
    return this.updateScript(id, (script) => {
      script.name = trimmed;
      script.filePath = script.filePath.replace(/[^/\\]+$/, `${trimmed}${script.filePath.slice(script.filePath.lastIndexOf("."))}`);
    });
  }

  log(level: ConsoleEntry["level"], message: string): void {
    this.state.console.push({ level, message, time: Date.now() });
    if (this.state.console.length > 500) this.state.console.shift();
  }

  clearConsole(): void {
    this.state.console.length = 0;
  }

  loadScene(scene: Scene): void {
    this.pushHistory();
    this.state.scene = scene;
    this.state.selection = [];
  }

  private applySnapshot(snapshot: string): void {
    const parsed = JSON.parse(snapshot) as { scene: Scene; selection: EntityId[] };
    this.state.scene = parsed.scene;
    this.state.selection = parsed.selection;
  }
}

export const store = new EditorStore();
export const editorState = readonly(store.state);
