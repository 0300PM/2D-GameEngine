import { store } from "../core/store";
import { saveProject, restoreIntoStore, sceneToJson } from "../core/scene";
import type { EditorApi, EditorPlugin, PanelDescriptor } from "../core/plugin";
import { button, clear, el, formatTime, panelSection } from "../ui/dom";
import type { BenchmarkSample, ProjectFile, TestCaseResult } from "../core/types";

function createFilesPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "files",
    title: "Pliki projektu",
    slot: "left",
    order: 20,
    render(container) {
      const body = el("div", { class: "b2d-panel-body" });
      const search = el("input", { class: "b2d-input", type: "search", placeholder: "Szukaj pliku…" });
      container.append(el("div", { class: "b2d-panel", style: "flex:1 1 auto; min-height:0;" }, [el("header", { class: "b2d-panel-head" }, [el("span", { text: "Pliki" })]), el("div", { class: "b2d-panel-body" }, [search]), body]));

      const addFile = (path: string, bytes = 0): void => {
        const file: ProjectFile = { path, kind: path.split(".").pop() ?? "file", bytes, modified: Date.now(), dirty: false };
        store.set("files", [...store.get().files, file]);
      };

      const render = (): void => {
        clear(body);
        const filter = search.value.toLowerCase();
        const files = store.get().files.filter((file) => file.path.toLowerCase().includes(filter));
        if (files.length === 0) {
          body.append(el("div", { class: "b2d-empty", text: "Brak plików w projekcie." }));
        }
        const list = el("div", { class: "b2d-list" });
        for (const file of files) {
          const item = el("button", { class: "b2d-list-item", type: "button" }, [
            el("span", { text: file.dirty ? "●" : "○" }),
            el("span", { text: file.path }),
            el("span", { class: "b2d-spacer" }),
            el("span", { class: "b2d-badge", text: file.kind })
          ]);
          item.addEventListener("click", () => {
            store.set("activeScenePath", file.path);
            api.log(`Otworzono ${file.path}`, "info");
          });
          list.append(item);
        }
        body.append(list);
        body.append(
          button("+ Dodaj plik", () => {
            const path = window.prompt("Ścieżka pliku", `scenes/scene-${store.get().files.length + 1}.json`);
            if (path) addFile(path, 512);
          })
        );
      };
      search.addEventListener("input", render);
      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("files") || changed.includes("*")) render();
      });
      api.registerCleanup(unsubscribe);
    }
  };
}

function createTestingPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "testing",
    title: "Testy",
    slot: "right",
    order: 30,
    render(container) {
      const body = el("div", { class: "b2d-panel-body" });
      container.append(el("div", { class: "b2d-panel" }, [el("header", { class: "b2d-panel-head" }, [el("span", { text: "Testy i benchmarki" })]), body]));

      const runTests = (): void => {
        const state = store.get();
        const results: TestCaseResult[] = [
          { name: "scena ma nazwę", suite: "scene", passed: state.scene.name.length > 0, durationMs: 0.1, message: "" },
          { name: "obiekty mają unikalne id", suite: "scene", passed: new Set(state.scene.entities.map((entity) => entity.id)).size === state.scene.entities.length, durationMs: 0.2, message: "" },
          { name: "transform jest skończony", suite: "scene", passed: state.scene.entities.every((entity) => Number.isFinite(entity.transform.position.x)), durationMs: 0.1, message: "" }
        ];
        store.set("tests", results);
        const failed = results.filter((result) => !result.passed).length;
        api.log(`Testy: ${results.length - failed}/${results.length} zaliczonych`, failed === 0 ? "success" : "error");
      };

      const runBenchmark = (): void => {
        const samples: BenchmarkSample[] = [];
        for (const name of ["serialize", "hit-test", "graph"]) {
          const iterations = 200;
          const start = performance.now();
          for (let index = 0; index < iterations; index += 1) {
            if (name === "serialize") sceneToJson(store.get().scene);
            if (name === "hit-test") {
              const entities = store.get().scene.entities;
              entities.filter((entity) => entity.transform.position.x > 0);
            }
            if (name === "graph") store.get().graph.nodes.length;
          }
          const total = performance.now() - start;
          samples.push({ name, averageMs: total / iterations, opsPerSecond: iterations / (total / 1000), iterations });
        }
        store.set("benchmarks", samples);
        api.log("Benchmark zakończony", "success");
      };

      const render = (): void => {
        clear(body);
        body.append(button("Uruchom testy", runTests), button("Uruchom benchmark", runBenchmark));
        const state = store.get();
        if (state.tests.length > 0) {
          body.append(
            panelSection(
              "Wyniki testów",
              state.tests.map((result) =>
                el("div", { class: "b2d-field-label", text: `${result.passed ? "✓" : "✗"} ${result.name} (${result.durationMs.toFixed(2)} ms)` })
              )
            )
          );
        }
        if (state.benchmarks.length > 0) {
          body.append(
            panelSection(
              "Benchmark",
              state.benchmarks.map((sample) =>
                el("div", { class: "b2d-field-label", text: `${sample.name}: ${sample.averageMs.toFixed(3)} ms/op, ${Math.round(sample.opsPerSecond)} ops/s` })
              )
            )
          );
        }
      };
      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("tests") || changed.includes("benchmarks") || changed.includes("*")) render();
      });
      api.registerCleanup(unsubscribe);
    }
  };
}

function createVersionPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "versions",
    title: "Wersje",
    slot: "right",
    order: 40,
    render(container) {
      const body = el("div", { class: "b2d-panel-body" });
      container.append(el("div", { class: "b2d-panel" }, [el("header", { class: "b2d-panel-head" }, [el("span", { text: "Wersje i backupy" })]), body]));

      const render = (): void => {
        clear(body);
        const state = store.get();
        body.append(
          button("Zapisz wersję", () => {
            const revision = state.versions.length + 1;
            const files = state.files.map((file) => file.path);
            store.set("versions", [...state.versions, { revision, message: `Snapshot ${revision}`, created: Date.now(), files }]);
            store.set("backups", [
              ...state.backups,
              { id: `backup${state.backups.length + 1}`, path: state.activeScenePath || "scena.json", bytes: JSON.stringify(state.scene).length, created: Date.now() }
            ]);
            api.log(`Zapisano wersję r${revision}`, "success");
          })
        );
        if (state.versions.length > 0) {
          body.append(
            panelSection(
              "Historia",
              state.versions
                .slice()
                .reverse()
                .map((version) => el("div", { class: "b2d-field-label", text: `r${version.revision} — ${version.message} (${formatTime(version.created)})` }))
            )
          );
        }
        if (state.backups.length > 0) {
          body.append(
            panelSection(
              "Backupy",
              state.backups
                .slice(-5)
                .reverse()
                .map((backup) => el("div", { class: "b2d-field-label", text: `${backup.id} — ${backup.path} (${backup.bytes} B)` }))
            )
          );
        }
      };
      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("versions") || changed.includes("backups") || changed.includes("*")) render();
      });
      api.registerCleanup(unsubscribe);
    }
  };
}

export const projectPlugin: EditorPlugin = {
  id: "b2d.project",
  name: "Projekt",
  version: "1.0.0",
  description: "Pliki projektu, testy, benchmarki, wersje i backupy",
  activate(context) {
    const api = context.api;
    api.panels.register(createFilesPanel(api));
    api.panels.register(createTestingPanel(api));
    api.panels.register(createVersionPanel(api));
    api.commands.register({
      id: "scene.save",
      title: "Zapisz scenę",
      category: "Scena",
      shortcut: "Ctrl+S",
      run: () => {
        saveProject(store.get().scene);
        store.log("success", "Scena zapisana");
      }
    });
    api.commands.register({
      id: "scene.load",
      title: "Wczytaj scenę",
      category: "Scena",
      shortcut: "Ctrl+O",
      run: () => {
        if (!restoreIntoStore()) store.log("warn", "Brak zapisanej sceny");
      }
    });
    api.log("Plugin projektu aktywowany", "success");
  }
};
