import { store } from "../core/store";
import type { EditorApi, EditorPlugin, PanelDescriptor } from "../core/plugin";
import { button, clear, el, numberField, panelSection } from "../ui/dom";
import type { Graph, GraphNode } from "../core/types";

const nodeTemplates: Array<Omit<GraphNode, "id" | "x" | "y">> = [
  { type: "event.start", title: "Start", inputs: [], outputs: ["exec"], properties: {} },
  { type: "event.tick", title: "Tick", inputs: ["delta"], outputs: ["exec"], properties: {} },
  { type: "math.add", title: "Dodaj", inputs: ["a", "b"], outputs: ["result"], properties: {} },
  { type: "math.multiply", title: "Mnóż", inputs: ["a", "b"], outputs: ["result"], properties: {} },
  { type: "entity.move", title: "Przesuń", inputs: ["entity", "vector"], outputs: ["exec"], properties: {} },
  { type: "debug.log", title: "Log", inputs: ["message"], outputs: ["exec"], properties: {} }
];

function createGraphPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "graph",
    title: "Graf",
    slot: "center",
    order: 30,
    render(container) {
      const canvas = el("div", { class: "b2d-graph" });
      const head = el("div", { class: "b2d-tabs" }, [
        button("+ Węzeł", () => {
          const template = nodeTemplates[Math.floor(Math.random() * nodeTemplates.length)];
          const graph = store.get().graph;
          const node: GraphNode = {
            ...template,
            id: `node${Date.now().toString(36)}`,
            x: 40 + (graph.nodes.length % 4) * 190,
            y: 40 + Math.floor(graph.nodes.length / 4) * 130
          };
          store.set("graph", { ...graph, nodes: [...graph.nodes, node] });
          api.log(`Dodano węzeł ${node.title}`, "info");
        }),
        button("Połącz", () => {
          const graph = store.get().graph;
          if (graph.nodes.length < 2) return;
          const last = graph.nodes[graph.nodes.length - 1];
          const previous = graph.nodes[graph.nodes.length - 2];
          store.set("graph", {
            ...graph,
            links: [...graph.links, { fromNode: previous.id, fromPort: previous.outputs[0] ?? "out", toNode: last.id, toPort: last.inputs[0] ?? "in" }]
          });
        }),
        button("Wyczyść", () => store.set("graph", { nodes: [], links: [] })),
        el("div", { class: "b2d-spacer" }),
        button("Uruchom", () => runGraph(api))
      ]);
      container.append(head, canvas);

      const render = (): void => {
        clear(canvas);
        const graph = store.get().graph;
        if (graph.nodes.length === 0) {
          canvas.append(el("div", { class: "b2d-empty", text: "Graf jest pusty. Dodaj węzeł, aby zacząć." }));
          return;
        }
        const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
        svg.setAttribute("width", "2000");
        svg.setAttribute("height", "1400");
        svg.style.position = "absolute";
        svg.style.pointerEvents = "none";
        for (const link of graph.links) {
          const from = graph.nodes.find((node) => node.id === link.fromNode);
          const to = graph.nodes.find((node) => node.id === link.toNode);
          if (!from || !to) continue;
          const line = document.createElementNS("http://www.w3.org/2000/svg", "path");
          const x1 = from.x + 160;
          const y1 = from.y + 28;
          const x2 = to.x;
          const y2 = to.y + 28;
          line.setAttribute("d", `M ${x1} ${y1} C ${x1 + 60} ${y1}, ${x2 - 60} ${y2}, ${x2} ${y2}`);
          line.setAttribute("stroke", "#4cc2ff");
          line.setAttribute("fill", "none");
          line.setAttribute("stroke-width", "1.5");
          svg.append(line);
        }
        canvas.append(svg);
        for (const node of graph.nodes) {
          const nodeEl = el("div", { class: "b2d-node" });
          nodeEl.style.left = `${node.x}px`;
          nodeEl.style.top = `${node.y}px`;
          nodeEl.append(
            el("div", { class: "b2d-node-head", text: node.title }),
            el("div", { class: "b2d-node-body" }, [
              ...node.inputs.map((port) => el("div", { class: "b2d-node-port" }, [el("span", { text: `◀ ${port}` })])),
              ...node.outputs.map((port) => el("div", { class: "b2d-node-port" }, [el("span", { class: "b2d-spacer" }), el("span", { text: `${port} ▶` })]))
            ])
          );
          let drag: { x: number; y: number; ox: number; oy: number } | null = null;
          nodeEl.addEventListener("pointerdown", (event) => {
            drag = { x: event.clientX, y: event.clientY, ox: node.x, oy: node.y };
            nodeEl.setPointerCapture(event.pointerId);
          });
          nodeEl.addEventListener("pointermove", (event) => {
            if (!drag) return;
            node.x = drag.ox + (event.clientX - drag.x);
            node.y = drag.oy + (event.clientY - drag.y);
            nodeEl.style.left = `${node.x}px`;
            nodeEl.style.top = `${node.y}px`;
          });
          nodeEl.addEventListener("pointerup", (event) => {
            if (!drag) return;
            drag = null;
            nodeEl.releasePointerCapture(event.pointerId);
            store.set("graph", { ...store.get().graph });
          });
          canvas.append(nodeEl);
        }
      };

      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("graph") || changed.includes("*")) render();
      });
      api.registerCleanup(unsubscribe);
    }
  };
}

function runGraph(api: EditorApi): void {
  const graph: Graph = store.get().graph;
  if (graph.nodes.length === 0) {
    api.log("Graf jest pusty", "warn");
    return;
  }
  const visited = new Set<string>();
  let executed = 0;
  const visit = (id: string): void => {
    if (visited.has(id)) return;
    visited.add(id);
    executed += 1;
    for (const link of graph.links.filter((candidate) => candidate.fromNode === id)) visit(link.toNode);
  };
  for (const node of graph.nodes) visit(node.id);
  const hasCycle = executed !== graph.nodes.length;
  api.log(hasCycle ? "Wykryto cykl w grafie" : `Graf wykonany: ${executed} węzłów`, hasCycle ? "error" : "success");
}

function createMaterialsPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "materials",
    title: "Materiały",
    slot: "right",
    order: 20,
    render(container) {
      const body = el("div", { class: "b2d-panel-body" });
      container.append(el("div", { class: "b2d-panel" }, [el("header", { class: "b2d-panel-head" }, [el("span", { text: "Materiały" })]), body]));
      const render = (): void => {
        clear(body);
        const materials = store.get().materials;
        if (materials.length === 0) {
          body.append(el("div", { class: "b2d-empty", text: "Brak materiałów." }));
        }
        for (const material of materials) {
          const section = panelSection(material.name, [
            el("div", { class: "b2d-field-label", text: `Shader: ${material.shader}` }),
            ...Object.entries(material.parameters).map(([key, value]) =>
              numberField(value, (next) => {
                material.parameters[key] = next;
                store.set("materials", [...store.get().materials]);
                api.log(`Materiał ${material.name}.${key} = ${next}`, "info");
              }, 0.05, key)
            )
          ]);
          body.append(section);
        }
        body.append(
          button("+ Nowy materiał", () => {
            const name = `material-${store.get().materials.length + 1}`;
            store.set("materials", [
              ...store.get().materials,
              { name, shader: "sprite", blendMode: "alpha", parameters: { opacity: 1 } }
            ]);
            api.log(`Utworzono materiał ${name}`, "success");
          })
        );
      };
      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("materials") || changed.includes("*")) render();
      });
      api.registerCleanup(unsubscribe);
    }
  };
}

export const graphPlugin: EditorPlugin = {
  id: "b2d.graph",
  name: "Edytor grafu",
  version: "1.0.0",
  description: "Wizualny edytor skryptów węzłowych",
  activate(context) {
    context.api.panels.register(createGraphPanel(context.api));
    context.api.panels.register(createMaterialsPanel(context.api));
    context.api.commands.register({
      id: "graph.run",
      title: "Uruchom graf",
      category: "Graf",
      run: () => runGraph(context.api)
    });
    context.api.log("Plugin edytora grafu aktywowany", "success");
  }
};
