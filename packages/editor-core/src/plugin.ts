import type { Component } from "vue";

export interface Disposable {
  dispose(): void;
}

export interface Command {
  id: string;
  title: string;
  category?: string;
  shortcut?: string;
  run(...args: unknown[]): unknown;
}

export interface PanelRegistration {
  id: string;
  title: string;
  slot: PanelSlot;
  order?: number;
  component: Component;
}

export type PanelSlot = "left" | "center" | "right" | "bottom";

export interface EditorPlugin {
  id: string;
  name: string;
  version: string;
  description?: string;
  author?: string;
  category?: "panel" | "system" | "scripting" | "asset" | "integration";
  tags?: string[];
  panels?: PanelRegistration[];
  commands?: Command[];
  setup?(api: EditorApi): void | Promise<void>;
  teardown?(): void;
}

export class CommandRegistry {
  private readonly commands = new Map<string, Command>();

  register(command: Command): Disposable {
    if (this.commands.has(command.id)) throw new Error(`command ${command.id} already registered`);
    this.commands.set(command.id, command);
    return { dispose: () => this.commands.delete(command.id) };
  }

  get(id: string): Command | undefined {
    return this.commands.get(id);
  }

  list(): Command[] {
    return [...this.commands.values()].sort((left, right) => left.id.localeCompare(right.id));
  }

  execute(id: string, ...args: unknown[]): unknown {
    const command = this.commands.get(id);
    if (!command) throw new Error(`unknown command ${id}`);
    return command.run(...args);
  }
}

export class PanelRegistry {
  private readonly panels = new Map<string, PanelRegistration>();

  register(panel: PanelRegistration): Disposable {
    if (this.panels.has(panel.id)) throw new Error(`panel ${panel.id} already registered`);
    this.panels.set(panel.id, panel);
    return { dispose: () => this.panels.delete(panel.id) };
  }

  forSlot(slot: PanelSlot): PanelRegistration[] {
    return [...this.panels.values()]
      .filter((panel) => panel.slot === slot)
      .sort((left, right) => (left.order ?? 100) - (right.order ?? 100) || left.title.localeCompare(right.title));
  }

  list(): PanelRegistration[] {
    return [...this.panels.values()];
  }
}

export class PluginHost {
  private readonly active = new Map<string, EditorPlugin>();
  private readonly failed = new Map<string, string>();

  loaded(): EditorPlugin[] {
    return [...this.active.values()];
  }

  failures(): Array<{ plugin: EditorPlugin; error: string }> {
    return [...this.failed.entries()].map(([id, error]) => ({
      plugin: this.active.get(id) ?? ({ id, name: id, version: "0.0.0" } as EditorPlugin),
      error
    }));
  }

  has(id: string): boolean {
    return this.active.has(id);
  }

  constructor(private readonly api: EditorApi) {}

  async activate(plugin: EditorPlugin): Promise<void> {
    if (this.active.has(plugin.id)) throw new Error(`plugin ${plugin.id} already active`);
    try {
      for (const panel of plugin.panels ?? []) this.api.panels.register(panel);
      for (const command of plugin.commands ?? []) this.api.commands.register(command);
      await plugin.setup?.(this.api);
    } catch (error) {
      this.failed.set(plugin.id, String(error));
      throw error;
    }
    this.failed.delete(plugin.id);
    this.active.set(plugin.id, plugin);
  }

  deactivate(id: string): boolean {
    const plugin = this.active.get(id);
    if (!plugin) return false;
    plugin.teardown?.();
    this.active.delete(id);
    return true;
  }

  list(): string[] {
    return [...this.active.keys()];
  }
}

export interface EditorApi {
  readonly version: string;
  readonly commands: CommandRegistry;
  readonly panels: PanelRegistry;
  log(message: string, level?: "info" | "warn" | "error" | "success"): void;
}

export interface BridgeInvoker {
  invoke<T = unknown>(method: string, params?: unknown): Promise<T>;
}

export type BridgeFactory = () => BridgeInvoker;
