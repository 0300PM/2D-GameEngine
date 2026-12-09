import { CommandRegistry, EventBus, PanelRegistry, PluginHost, type EditorApi } from "./core/plugin";
import { store } from "./core/store";
import { createHierarchyPanel, createInspectorPanel } from "./panels/hierarchy";
import { createViewportPanel } from "./panels/viewport";
import { createConsolePanel, createStatusBar, createToolbar } from "./panels/console";
import { graphPlugin } from "./panels/graph";
import { projectPlugin } from "./panels/project";
import type { PanelSlot } from "./core/plugin";
import "./styles/editor.css";

class PanelHostImpl {
  constructor(private readonly container: HTMLElement) {}

  mount(slot: PanelSlot): HTMLElement {
    let element = this.container.querySelector<HTMLElement>(`[data-slot="${slot}"]`);
    if (!element) {
      element = document.createElement("div");
      element.className = "b2d-slot";
      element.dataset.slot = slot;
      this.container.append(element);
    }
    return element;
  }
}

export async function bootstrap(root: HTMLElement): Promise<void> {
  const body = document.createElement("div");
  body.className = "b2d-body";
  const header = document.createElement("div");
  header.className = "b2d-toolbar";
  const status = document.createElement("div");
  root.innerHTML = "";
  root.append(header, body, status);

  const events = new EventBus();
  const commands = new CommandRegistry();
  const panels = new PanelRegistry();

  const api: EditorApi = {
    version: "1.0.0",
    commands,
    panels,
    events,
    log: (message, level = "info") => store.log(level, message),
    registerCleanup: () => {}
  };

  header.append(...Array.from(createToolbar(api).childNodes));
  status.append(...Array.from(createStatusBar().childNodes));

  const host = new PanelHostImpl(body);
  const pluginHost = new PluginHost(api);

  panels.register(createHierarchyPanel(api));
  panels.register(createViewportPanel(api));
  panels.register(createInspectorPanel(api));
  panels.register(createConsolePanel());

  commands.register({
    id: "scene.new",
    title: "Nowa scena",
    category: "Scena",
    run: () => {
      store.reset();
      store.log("info", "Utworzono nową scenę");
    }
  });
  commands.register({
    id: "edit.undo",
    title: "Cofnij",
    category: "Edycja",
    shortcut: "Ctrl+Z",
    run: () => {
      if (!store.undo()) store.log("warn", "Nie ma czego cofnąć");
    }
  });
  commands.register({
    id: "edit.redo",
    title: "Ponów",
    category: "Edycja",
    shortcut: "Ctrl+Y",
    run: () => {
      if (!store.redo()) store.log("warn", "Nie ma czego ponowić");
    }
  });
  commands.register({
    id: "edit.delete",
    title: "Usuń zaznaczone",
    category: "Edycja",
    shortcut: "Delete",
    run: () => store.deleteEntities([...store.get().selection])
  });
  commands.register({
    id: "edit.duplicate",
    title: "Duplikuj zaznaczone",
    category: "Edycja",
    shortcut: "Ctrl+D",
    run: () => store.duplicateSelection()
  });

  await pluginHost.activate(graphPlugin, host.mount("center"));
  await pluginHost.activate(projectPlugin, host.mount("left"));

  const renderSlot = (slot: PanelSlot): void => {
    const container = host.mount(slot);
    const existing = container.querySelectorAll<HTMLElement>(".b2d-panel");
    if (existing.length > 0) return;
    for (const panel of panels.forSlot(slot)) {
      const panelElement = document.createElement("div");
      container.append(panelElement);
      panel.render(panelElement);
    }
  };
  for (const slot of ["left", "center", "right", "bottom"] as PanelSlot[]) renderSlot(slot);

  window.addEventListener("keydown", (event) => {
    const modifier = event.ctrlKey || event.metaKey;
    if (modifier && event.key.toLowerCase() === "z") {
      event.preventDefault();
      commands.execute("edit.undo");
      return;
    }
    if (modifier && event.key.toLowerCase() === "y") {
      event.preventDefault();
      commands.execute("edit.redo");
      return;
    }
    if (modifier && event.key.toLowerCase() === "d") {
      event.preventDefault();
      commands.execute("edit.duplicate");
      return;
    }
    if (modifier && event.key.toLowerCase() === "s") {
      event.preventDefault();
      commands.execute("scene.save");
      return;
    }
    if (event.key === "Delete") commands.execute("edit.delete");
  });

  store.log("success", "B2D Editor uruchomiony");
  store.log("info", "Pluginy: b2d.graph, b2d.project");
}
