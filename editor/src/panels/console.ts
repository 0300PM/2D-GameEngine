import { store } from "../core/store";
import type { EditorApi, PanelDescriptor } from "../core/plugin";
import { button, clear, el, formatTime } from "../ui/dom";

export function createConsolePanel(): PanelDescriptor {
  return {
    id: "console",
    title: "Konsola",
    slot: "bottom",
    order: 20,
    render(container) {
      const body = el("div", { class: "b2d-console" });
      const head = el("header", { class: "b2d-panel-head" }, [
        el("span", { text: "Konsola" }),
        el("div", { class: "b2d-row" }, [
          button("Wyczyść", () => store.clearConsole()),
          button("Test logu", () => store.log("success", "Konsola działa poprawnie"))
        ])
      ]);
      container.append(el("div", { class: "b2d-panel", style: "flex:1 1 auto; min-height:0; border-bottom:none;" }, [head, body]));

      const render = (): void => {
        clear(body);
        const entries = store.get().console.slice(-200);
        if (entries.length === 0) {
          body.append(el("div", { class: "b2d-empty", text: "Brak wpisów." }));
          return;
        }
        for (const entry of entries) {
          body.append(
            el("div", { class: "b2d-console-line", "data-level": entry.level, text: `[${formatTime(entry.time)}] ${entry.message}` })
          );
        }
        body.scrollTop = body.scrollHeight;
      };
      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("console") || changed.includes("*")) render();
      });
      return { dispose: unsubscribe };
    }
  };
}

export function createToolbar(api: EditorApi): HTMLElement {
  const toolbar = el("div", { class: "b2d-toolbar" }, [el("span", { class: "b2d-brand", text: "B2D EDITOR" })]);

  toolbar.append(
    button("Nowa scena", () => {
      api.commands.execute("scene.new");
    }),
    button("Zapisz", () => {
      api.commands.execute("scene.save");
    }),
    button("Wczytaj", () => {
      api.commands.execute("scene.load");
    }),
    button("Cofnij", () => {
      api.commands.execute("edit.undo");
    }),
    button("Ponów", () => {
      api.commands.execute("edit.redo");
    }),
    el("div", { class: "b2d-spacer" }),
    el("span", { class: "b2d-badge", text: `v${api.version}` })
  );

  const spacer = el("div", { class: "b2d-spacer" });
  toolbar.append(spacer);
  return toolbar;
}

export function createStatusBar(): HTMLElement {
  const wrapper = el("div", { class: "b2d-status-content" });
  const text = el("span", { text: "Gotowe" });
  const count = el("span", { text: "0 obiektów" });
  const zoom = el("span", { text: "zoom 100%" });
  wrapper.append(text, count, zoom, el("div", { class: "b2d-spacer" }));
  store.subscribe((state) => {
    count.textContent = `${state.scene.entities.length} obiektów`;
    zoom.textContent = `zoom ${Math.round(state.zoom * 100)}%`;
    text.textContent = state.playing ? "Odtwarzanie" : "Gotowe";
  });
  return wrapper;
}
