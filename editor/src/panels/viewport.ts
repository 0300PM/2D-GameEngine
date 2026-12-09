import { attachViewportInput, createViewState, drawViewport } from "../core/viewport";
import { store } from "../core/store";
import type { EditorApi, PanelDescriptor } from "../core/plugin";
import { button, el } from "../ui/dom";

export function createViewportPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "viewport",
    title: "Scena",
    slot: "center",
    order: 10,
    render(container) {
      const view = createViewState();
      const canvas = el("canvas", { class: "b2d-viewport" }) as HTMLCanvasElement;
      const wrap = el("div", { class: "b2d-viewport-wrap" }, [canvas]);
      wrap.style.flex = "1 1 auto";
      wrap.style.minHeight = "0";

      const tools: Array<{ id: "select" | "move" | "rotate" | "scale"; label: string }> = [
        { id: "select", label: "Zaznacz" },
        { id: "move", label: "Przesuń" },
        { id: "rotate", label: "Obróć" },
        { id: "scale", label: "Skaluj" }
      ];
      const toolButtons = tools.map((tool) =>
        button(tool.label, () => {
          store.set("transformTool", tool.id);
          syncTools();
        })
      );
      const gridButton = button("Siatka", () => {
        store.set("gridVisible", !store.get().gridVisible);
        syncTools();
      });
      const zoomLabel = el("span", { class: "b2d-badge", text: "100%" });

      const syncTools = (): void => {
        const state = store.get();
        tools.forEach((tool, index) => {
          toolButtons[index].setAttribute("aria-pressed", state.transformTool === tool.id ? "true" : "false");
        });
        gridButton.setAttribute("aria-pressed", state.gridVisible ? "true" : "false");
        zoomLabel.textContent = `${Math.round(view.zoom * 100)}%`;
      };

      const bar = el("div", { class: "b2d-tabs" }, [
        ...toolButtons,
        el("div", { class: "b2d-spacer" }),
        gridButton,
        button("Dopasuj", () => {
          const state = store.get();
          if (state.scene.entities.length === 0) {
            view.camera = { x: 0, y: 0 };
            view.zoom = 1;
          } else {
            const xs = state.scene.entities.map((entity) => entity.transform.position.x);
            const ys = state.scene.entities.map((entity) => entity.transform.position.y);
            const minX = Math.min(...xs) - 120;
            const maxX = Math.max(...xs) + 120;
            const minY = Math.min(...ys) - 120;
            const maxY = Math.max(...ys) + 120;
            view.camera = { x: (minX + maxX) / 2, y: (minY + maxY) / 2 };
            const zoomX = canvas.clientWidth / Math.max(1, maxX - minX);
            const zoomY = canvas.clientHeight / Math.max(1, maxY - minY);
            view.zoom = Math.max(0.1, Math.min(4, Math.min(zoomX, zoomY)));
          }
          syncTools();
          draw();
        }),
        zoomLabel
      ]);

      container.append(bar, wrap);

      let frame = 0;
      const scheduleDraw = (): void => {
        if (frame !== 0) return;
        frame = requestAnimationFrame(() => {
          frame = 0;
          draw();
        });
      };

      const draw = (): void => {
        const context = canvas.getContext("2d");
        if (!context) return;
        const ratio = window.devicePixelRatio || 1;
        const state = store.get();
        const width = Math.max(1, Math.floor(canvas.clientWidth * ratio));
        const height = Math.max(1, Math.floor(canvas.clientHeight * ratio));
        if (canvas.width !== width || canvas.height !== height) {
          canvas.width = width;
          canvas.height = height;
        }
        context.setTransform(ratio, 0, 0, ratio, 0, 0);
        context.clearRect(0, 0, canvas.width, canvas.height);
        drawViewport(context, view, {
          gridSize: Math.max(4, state.snap || 8),
          showGrid: state.gridVisible,
          showBounds: true,
          playhead: state.playhead
        });
        zoomLabel.textContent = `${Math.round(view.zoom * 100)}%`;
      };

      const observer = new ResizeObserver(() => draw());
      observer.observe(wrap);
      const detach = attachViewportInput(canvas, view);
      const unsubscribe = store.subscribe((_state, changed) => {
        if (
          changed.includes("scene") ||
          changed.includes("selection") ||
          changed.includes("snap") ||
          changed.includes("gridVisible") ||
          changed.includes("transformTool") ||
          changed.includes("*")
        ) {
          syncTools();
          scheduleDraw();
        }
      });

      requestAnimationFrame(() => {
        syncTools();
        draw();
      });
      api.log("Widok sceny gotowy — przeciągaj obiekty, kółko myszy = zoom", "info");

      api.registerCleanup(() => {
        detach();
        observer.disconnect();
        unsubscribe();
        if (frame !== 0) cancelAnimationFrame(frame);
      });
    }
  };
}
