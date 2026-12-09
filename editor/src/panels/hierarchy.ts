import { store } from "../core/store";
import { hierarchyOrder } from "../core/scene";
import type { EditorApi, PanelDescriptor } from "../core/plugin";
import { button, clear, el } from "../ui/dom";
import type { ComponentData, Entity } from "../core/types";

export function createHierarchyPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "hierarchy",
    title: "Hierarchia",
    slot: "left",
    order: 10,
    render(container) {
      const body = el("div", { class: "b2d-panel-body" });
      body.style.padding = "6px";
      const head = el("header", { class: "b2d-panel-head" }, [
        el("span", { text: "Hierarchia" }),
        el("div", { class: "b2d-row" }, [
          button("+", () => {
            const entity = store.createEntity(`Obiekt ${store.get().scene.entities.length + 1}`);
            api.log(`Dodano obiekt ${entity.name}`, "info");
          }),
          button("⧉", () => store.duplicateSelection()),
          button("−", () => {
            const count = store.deleteEntities([...store.get().selection]);
            if (count > 0) api.log(`Usunięto ${count} obiekt(y)`, "warn");
          })
        ])
      ]);
      const scroll = el("div", { style: "flex:1 1 auto; min-height:0; overflow:auto; padding:6px;" });
      container.append(el("div", { class: "b2d-panel", style: "flex:1 1 auto; min-height:0;" }, [head, scroll]));

      const rename = (entity: Entity): void => {
        const name = window.prompt("Nazwa obiektu", entity.name);
        if (!name || name.trim().length === 0) return;
        store.pushHistory();
        store.updateEntity(entity.id, (target) => {
          target.name = name.trim();
        });
      };

      const render = (): void => {
        clear(scroll);
        const state = store.get();
        const entries = hierarchyOrder(state.scene);
        if (entries.length === 0) {
          scroll.append(el("div", { class: "b2d-empty", text: "Brak obiektów w scenie" }));
          return;
        }
        const list = el("div", { class: "b2d-list" });
        for (const { entity, depth } of entries) {
          const item = el("button", {
            class: "b2d-list-item",
            type: "button",
            "aria-selected": state.selection.includes(entity.id) ? "true" : "false"
          });
          item.style.paddingLeft = `${6 + depth * 14}px`;
          const dot = el("span", { text: "◆" });
          dot.style.color = entity.active ? "#4b9fff" : "#4b5563";
          dot.style.fontSize = "9px";
          item.append(dot, el("span", { text: entity.name }));
          item.addEventListener("click", (event) => store.select([entity.id], event.shiftKey));
          item.addEventListener("dblclick", () => rename(entity));
          list.append(item);
        }
        scroll.append(list);
      };

      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("scene") || changed.includes("selection") || changed.includes("*")) render();
      });
      api.registerCleanup(unsubscribe);
    }
  };
}

export function createInspectorPanel(api: EditorApi): PanelDescriptor {
  return {
    id: "inspector",
    title: "Inspektor",
    slot: "right",
    order: 10,
    render(container) {
      const body = el("div", { class: "b2d-panel-body" });
      container.append(
        el("div", { class: "b2d-panel" }, [
          el("header", { class: "b2d-panel-head" }, [el("span", { text: "Inspektor" })]),
          body
        ])
      );

      const render = (): void => {
        clear(body);
        const state = store.get();
        const selected = state.scene.entities.filter((entity) => state.selection.includes(entity.id));
        if (selected.length === 0) {
          body.append(
            el("div", { class: "b2d-section" }, [
              el("div", { class: "b2d-section-head" }, [el("h3", { text: "Scena" })]),
              el("div", { class: "b2d-section-body" }, [
                el("div", { class: "b2d-field" }, [
                  el("span", { class: "b2d-field-label", text: "Nazwa" }),
                  el("span", { text: state.scene.name })
                ]),
                el("div", { class: "b2d-field" }, [
                  el("span", { class: "b2d-field-label", text: "Obiekty" }),
                  el("span", { text: String(state.scene.entities.length) })
                ]),
                el("div", { class: "b2d-field" }, [
                  el("span", { class: "b2d-field-label", text: "Grawitacja" }),
                  el("span", { text: `${state.scene.gravity.x} / ${state.scene.gravity.y}` })
                ])
              ])
            ])
          );
          return;
        }
        if (selected.length > 1) {
          body.append(el("div", { class: "b2d-empty", text: `Zaznaczono ${selected.length} obiektów` }));
          return;
        }
        const entity = selected[0];
        const nameInput = el("input", { class: "b2d-input", type: "text", value: entity.name });
        nameInput.addEventListener("change", () => {
          store.pushHistory();
          store.updateEntity(entity.id, (target) => {
            target.name = nameInput.value;
          });
        });
        const transform = el("div", { class: "b2d-section" }, [
          el("div", { class: "b2d-section-head" }, [el("h3", { text: "Transform" })]),
          el("div", { class: "b2d-section-body" }, [
            el("label", { class: "b2d-field" }, [el("span", { class: "b2d-field-label", text: "Nazwa" }), nameInput]),
            numericField("X", entity.transform.position.x, (value) =>
              store.updateEntity(entity.id, (target) => {
                target.transform.position.x = value;
              })
            ),
            numericField("Y", entity.transform.position.y, (value) =>
              store.updateEntity(entity.id, (target) => {
                target.transform.position.y = value;
              })
            ),
            numericField("Rotacja", entity.transform.rotation, (value) =>
              store.updateEntity(entity.id, (target) => {
                target.transform.rotation = value;
              })
            ),
            numericField("Skala X", entity.transform.scale.x, (value) =>
              store.updateEntity(entity.id, (target) => {
                target.transform.scale.x = value;
              })
            ),
            numericField("Skala Y", entity.transform.scale.y, (value) =>
              store.updateEntity(entity.id, (target) => {
                target.transform.scale.y = value;
              })
            )
          ])
        ]);
        body.append(transform);

        const componentList = el("div", { class: "b2d-list" });
        for (const component of entity.components) {
          componentList.append(el("div", { class: "b2d-list-item" }, [el("span", { text: component.type })]));
        }
        if (entity.components.length === 0) {
          componentList.append(el("div", { class: "b2d-empty", text: "Brak komponentów" }));
        }
        body.append(
          el("div", { class: "b2d-section" }, [
            el("div", { class: "b2d-section-head" }, [el("h3", { text: "Komponenty" })]),
            el("div", { class: "b2d-section-body" }, [
              componentList,
              el("div", { class: "b2d-row" }, [
                button("+ Sprite", () => addComponent(entity.id, { type: "sprite", color: "#3d7bfd" })),
                button("+ Collider", () => addComponent(entity.id, { type: "collider", shape: "box" }))
              ])
            ])
          ])
        );
      };

      const addComponent = (id: number, component: ComponentData): void => {
        store.pushHistory();
        store.updateEntity(id, (target) => {
          if (target.components.some((existing) => existing.type === component.type)) return;
          target.components.push(component);
        });
      };

      render();
      const unsubscribe = store.subscribe((_state, changed) => {
        if (changed.includes("scene") || changed.includes("selection") || changed.includes("*")) render();
      });
      api.registerCleanup(unsubscribe);
    }
  };
}

function numericField(label: string, value: number, onChange: (value: number) => void): HTMLElement {
  const input = el("input", { class: "b2d-input", type: "number", value: String(value), step: "1" });
  input.addEventListener("change", () => {
    const parsed = Number(input.value);
    if (Number.isFinite(parsed)) onChange(parsed);
  });
  return el("label", { class: "b2d-field" }, [el("span", { class: "b2d-field-label", text: label }), input]);
}
