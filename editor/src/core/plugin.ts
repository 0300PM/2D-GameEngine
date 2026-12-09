export interface Disposable {
  dispose(): void;
}

export interface EditorApi {
  readonly version: string;
  readonly commands: CommandRegistry;
  readonly panels: PanelRegistry;
  readonly events: EventBus;
  log(message: string, level?: "info" | "warn" | "error" | "success"): void;
  registerCleanup(cleanup: () => void): void;
}

export interface EditorContext {
  api: EditorApi;
  root: HTMLElement;
}

export interface EditorPlugin {
  readonly id: string;
  readonly name: string;
  readonly version: string;
  readonly description?: string;
  activate(context: EditorContext): void | Promise<void>;
  deactivate?(): void;
}

export interface Command {
  id: string;
  title: string;
  category?: string;
  shortcut?: string;
  run(...args: unknown[]): unknown;
}

export class CommandRegistry {
  private commands = new Map<string, Command>();
  private history: string[] = [];

  register(command: Command): Disposable {
    if (this.commands.has(command.id)) throw new Error(`command ${command.id} already registered`);
    this.commands.set(command.id, command);
    return { dispose: () => this.commands.delete(command.id) };
  }

  unregister(id: string): boolean {
    return this.commands.delete(id);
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
    this.history.push(id);
    if (this.history.length > 100) this.history.shift();
    return command.run(...args);
  }

  recent(): string[] {
    return [...this.history].reverse();
  }
}

export type PanelSlot = "left" | "center" | "right" | "bottom";

export interface PanelDescriptor {
  id: string;
  title: string;
  slot: PanelSlot;
  order?: number;
  icon?: string;
  render(container: HTMLElement): Disposable | void;
}

export class PanelRegistry {
  private panels = new Map<string, PanelDescriptor>();

  register(panel: PanelDescriptor): Disposable {
    if (this.panels.has(panel.id)) throw new Error(`panel ${panel.id} already registered`);
    this.panels.set(panel.id, panel);
    return { dispose: () => this.panels.delete(panel.id) };
  }

  unregister(id: string): boolean {
    return this.panels.delete(id);
  }

  get(id: string): PanelDescriptor | undefined {
    return this.panels.get(id);
  }

  forSlot(slot: PanelSlot): PanelDescriptor[] {
    return [...this.panels.values()]
      .filter((panel) => panel.slot === slot)
      .sort((left, right) => (left.order ?? 100) - (right.order ?? 100) || left.title.localeCompare(right.title));
  }

  list(): PanelDescriptor[] {
    return [...this.panels.values()];
  }
}

type Handler<T> = (payload: T) => void;

export class EventBus {
  private handlers = new Map<string, Set<Handler<unknown>>>();

  on<T>(event: string, handler: Handler<T>): Disposable {
    const set = this.handlers.get(event) ?? new Set<Handler<unknown>>();
    set.add(handler as Handler<unknown>);
    this.handlers.set(event, set);
    return {
      dispose: () => {
        set.delete(handler as Handler<unknown>);
      }
    };
  }

  emit<T>(event: string, payload: T): void {
    const set = this.handlers.get(event);
    if (!set) return;
    for (const handler of set) handler(payload);
  }

  count(event: string): number {
    return this.handlers.get(event)?.size ?? 0;
  }
}

export class PluginHost {
  private plugins = new Map<string, { plugin: EditorPlugin; disposables: Disposable[]; cleanups: Array<() => void> }>();

  constructor(private readonly api: EditorApi) {}

  async activate(plugin: EditorPlugin, root: HTMLElement): Promise<void> {
    if (this.plugins.has(plugin.id)) throw new Error(`plugin ${plugin.id} already active`);
    const record = { plugin, disposables: [] as Disposable[], cleanups: [] as Array<() => void> };
    this.plugins.set(plugin.id, record);
    const context: EditorContext = {
      api: {
        ...this.api,
        registerCleanup: (cleanup: () => void) => {
          record.cleanups.push(cleanup);
        }
      },
      root
    };
    await plugin.activate(context);
  }

  deactivate(id: string): boolean {
    const record = this.plugins.get(id);
    if (!record) return false;
    record.plugin.deactivate?.();
    for (const disposable of record.disposables) disposable.dispose();
    for (const cleanup of record.cleanups) cleanup();
    this.plugins.delete(id);
    return true;
  }

  active(): string[] {
    return [...this.plugins.keys()];
  }

  has(id: string): boolean {
    return this.plugins.has(id);
  }
}
