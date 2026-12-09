export type EntityId = number;

export interface Vec2 {
  x: number;
  y: number;
}

export interface Transform {
  position: Vec2;
  rotation: number;
  scale: Vec2;
}

export interface ComponentData {
  type: string;
  [key: string]: unknown;
}

export interface Entity {
  id: EntityId;
  name: string;
  parent: EntityId | null;
  transform: Transform;
  components: ComponentData[];
  tags: string[];
  active: boolean;
  visible: boolean;
}

export interface Scene {
  id: string;
  name: string;
  entities: Entity[];
  background: string;
  gravity: Vec2;
}

export interface ProjectFile {
  path: string;
  kind: string;
  bytes: number;
  modified: number;
  dirty: boolean;
}

export interface Material {
  name: string;
  shader: string;
  blendMode: string;
  parameters: Record<string, number>;
}

export interface ShaderSource {
  name: string;
  vertex: string;
  fragment: string;
}

export interface GraphNode {
  id: string;
  type: string;
  title: string;
  x: number;
  y: number;
  inputs: string[];
  outputs: string[];
  properties: Record<string, string>;
}

export interface GraphLink {
  fromNode: string;
  fromPort: string;
  toNode: string;
  toPort: string;
}

export interface Graph {
  nodes: GraphNode[];
  links: GraphLink[];
}

export interface ConsoleEntry {
  level: "info" | "warn" | "error" | "success";
  message: string;
  time: number;
}

export interface BenchmarkSample {
  name: string;
  averageMs: number;
  opsPerSecond: number;
  iterations: number;
}

export interface TestCaseResult {
  name: string;
  suite: string;
  passed: boolean;
  durationMs: number;
  message: string;
}

export interface CrashReport {
  id: string;
  summary: string;
  severity: "warning" | "error" | "fatal";
  created: number;
  handled: boolean;
}

export interface VersionCommit {
  revision: number;
  message: string;
  created: number;
  files: string[];
}

export interface BackupEntry {
  id: string;
  path: string;
  bytes: number;
  created: number;
}

export type TransformTool = "select" | "move" | "rotate" | "scale";

export type ScriptLanguage = "lua" | "csharp" | "native" | "visual";

export type ScriptState = "unloaded" | "loaded" | "initialized" | "running" | "paused" | "failed" | "disabled";

export interface ScriptField {
  name: string;
  type: "number" | "text" | "bool" | "vector";
  value: string;
}

export type AssetKind = "texture" | "sprite" | "sound" | "font" | "tileset" | "prefab" | "data";

export interface AssetItem {
  id: string;
  name: string;
  kind: AssetKind;
  source: string;
  width: number;
  height: number;
  bytes: number;
  color: string;
  tags: string[];
  pivot: Vec2;
  pixelsPerUnit: number;
  filter: "nearest" | "linear";
  wrap: "clamp" | "repeat" | "mirror";
  folder: string;
}

export interface ScriptAsset {
  id: string;
  name: string;
  language: ScriptLanguage;
  entity: string | null;
  source: string;
  filePath: string;
  state: ScriptState;
  enabled: boolean;
  executionOrder: number;
  fields: ScriptField[];
  error: string;
  breakpoints: number[];
  ticks: number;
  folder: string;
}

export interface ScriptDiagnostic {
  line: number;
  column: number;
  severity: "error" | "warning" | "info";
  message: string;
  code: string;
}

export interface ScriptApiEntry {
  name: string;
  signature: string;
  language: ScriptLanguage;
  module: string;
}
