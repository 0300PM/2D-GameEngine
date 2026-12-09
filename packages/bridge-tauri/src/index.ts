import { invoke } from "@tauri-apps/api/core";
import type { BridgeInvoker, EditorApi } from "@b2d/editor-core";

export interface StudioInfo {
  name: string;
  version: string;
  engine: string;
  platform: string;
  arch: string;
}

export interface RuntimeStatus {
  scene: string;
  objects: number;
  frames: number;
  fps: number;
  elapsedMs: number;
}

export interface ExportRequest {
  target: string;
  output: string;
  resolution: string;
  compress: boolean;
}

export interface ExportOutcome {
  target: string;
  artifact: string;
  bytes: number;
  stages: string[];
  warnings: string[];
}

export function isTauri(): boolean {
  return typeof window !== "undefined" && "__TAURI_INTERNALS__" in window;
}

export class TauriBridge implements BridgeInvoker {
  async invoke<T = unknown>(method: string, params?: unknown): Promise<T> {
    return invoke<T>(method, { params: params ?? {} });
  }

  info(): Promise<StudioInfo> {
    return this.invoke<StudioInfo>("studio_info");
  }

  runtimeStatus(): Promise<RuntimeStatus> {
    return this.invoke<RuntimeStatus>("runtime_status");
  }

  exportProject(request: ExportRequest): Promise<ExportOutcome> {
    return this.invoke<ExportOutcome>("export_project", request);
  }

  readFile(path: string): Promise<string> {
    return this.invoke<string>("read_text_file", { path });
  }

  writeFile(path: string, contents: string): Promise<void> {
    return this.invoke<void>("write_text_file", { path, contents });
  }

  listFiles(root: string): Promise<Array<{ path: string; bytes: number }>> {
    return this.invoke<Array<{ path: string; bytes: number }>>("list_project_files", { root });
  }
}

export class WebBridge implements BridgeInvoker {
  private readonly storage = new Map<string, string>();

  async invoke<T = unknown>(method: string, params?: unknown): Promise<T> {
    switch (method) {
      case "studio_info":
        return { name: "B2D Studio", version: "1.0.0", engine: "web", platform: "browser", arch: "wasm" } as T;
      case "runtime_status":
        return { scene: "Untitled", objects: 0, frames: 0, fps: 0, elapsedMs: 0 } as T;
      case "read_text_file": {
        const key = (params as { path: string }).path;
        return (this.storage.get(key) ?? "") as T;
      }
      case "write_text_file": {
        const { path, contents } = params as { path: string; contents: string };
        this.storage.set(path, contents);
        return undefined as T;
      }
      case "list_project_files":
        return [...this.storage.keys()].map((path) => ({ path, bytes: this.storage.get(path)?.length ?? 0 })) as T;
      case "export_project":
        return { target: "web", artifact: "dist/game.zip", bytes: 0, stages: ["collect"], warnings: [] } as T;
      default:
        throw new Error(`unknown bridge method ${method}`);
    }
  }
}

export class BridgeService {
  readonly impl: BridgeInvoker;
  readonly kind: "tauri" | "web";

  constructor(impl?: BridgeInvoker) {
    if (impl) {
      this.impl = impl;
      this.kind = "web";
      return;
    }
    this.kind = isTauri() ? "tauri" : "web";
    this.impl = this.kind === "tauri" ? new TauriBridge() : new WebBridge();
  }

  invoke<T = unknown>(method: string, params?: unknown): Promise<T> {
    return this.impl.invoke<T>(method, params);
  }
}

export const bridge = new BridgeService();

export const bridgePlugin = {
  id: "b2d.bridge-tauri",
  name: "Mostek Tauri",
  version: "1.0.0",
  description: "Warstwa komunikacji edytora z natywnym backendem Rust/C++.",
  setup: async (api: EditorApi) => {
    try {
      const info = await bridge.invoke<StudioInfo>("studio_info");
      api.log(`Backend: ${info.name} ${info.version} (${info.platform}/${info.arch})`, "success");
    } catch (error) {
      api.log(`Backend niedostępny: ${String(error)}`, "warn");
    }
  }
};
