export function el<K extends keyof HTMLElementTagNameMap>(
  tag: K,
  attributes: Record<string, string | number | boolean | undefined> = {},
  children: Array<Node | string> = []
): HTMLElementTagNameMap[K] {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(attributes)) {
    if (value === undefined || value === false) continue;
    if (key === "class") node.className = String(value);
    else if (key === "text") node.textContent = String(value);
    else if (key === "html") node.innerHTML = String(value);
    else node.setAttribute(key, value === true ? "" : String(value));
  }
  for (const child of children) node.append(child);
  return node;
}

export function button(label: string, onClick: () => void, className = "b2d-btn"): HTMLButtonElement {
  const node = el("button", { class: className, type: "button", text: label });
  node.addEventListener("click", onClick);
  return node;
}

export function numberField(
  value: number,
  onChange: (value: number) => void,
  step = 1,
  label?: string
): HTMLElement {
  const input = el("input", { class: "b2d-input", type: "number", value: String(value), step: String(step) });
  input.addEventListener("change", () => {
    const parsed = Number(input.value);
    if (Number.isFinite(parsed)) onChange(parsed);
  });
  if (!label) return input;
  return el("label", { class: "b2d-field" }, [el("span", { class: "b2d-field-label", text: label }), input]);
}

export function textField(value: string, onChange: (value: string) => void, label?: string): HTMLElement {
  const input = el("input", { class: "b2d-input", type: "text", value });
  input.addEventListener("change", () => onChange(input.value));
  if (!label) return input;
  return el("label", { class: "b2d-field" }, [el("span", { class: "b2d-field-label", text: label }), input]);
}

export function selectField(
  value: string,
  options: Array<{ value: string; label: string }>,
  onChange: (value: string) => void,
  label?: string
): HTMLElement {
  const select = el("select", { class: "b2d-input" });
  for (const option of options) {
    const node = el("option", { value: option.value, text: option.label });
    if (option.value === value) node.selected = true;
    select.append(node);
  }
  select.addEventListener("change", () => onChange(select.value));
  if (!label) return select;
  return el("label", { class: "b2d-field" }, [el("span", { class: "b2d-field-label", text: label }), select]);
}

export function checkboxField(checked: boolean, onChange: (checked: boolean) => void, label: string): HTMLElement {
  const input = el("input", { type: "checkbox" });
  input.checked = checked;
  input.addEventListener("change", () => onChange(input.checked));
  return el("label", { class: "b2d-check" }, [input, el("span", { text: label })]);
}

export function panelSection(title: string, children: Array<Node | string>): HTMLElement {
  return el("section", { class: "b2d-section" }, [
    el("header", { class: "b2d-section-head" }, [el("h3", { text: title })]),
    el("div", { class: "b2d-section-body" }, children)
  ]);
}

export function clear(node: HTMLElement): void {
  while (node.firstChild) node.removeChild(node.firstChild);
}

export function formatTime(epochMs: number): string {
  return new Date(epochMs).toLocaleTimeString();
}
