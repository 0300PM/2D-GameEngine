export type FieldType = "text" | "number" | "int" | "bool" | "select" | "color" | "range" | "vector2" | "vector3" | "textarea" | "list";

export interface SelectOption {
  value: string;
  label: string;
}

export interface FieldDef {
  key: string;
  label: string;
  type: FieldType;
  value: string | number | boolean | [number, number] | [number, number, number] | string[];
  options?: SelectOption[];
  min?: number;
  max?: number;
  step?: number;
  unit?: string;
  hint?: string;
}

export interface SectionDef {
  id: string;
  title: string;
  hint?: string;
  fields: FieldDef[];
}

export interface ActionDef {
  id: string;
  label: string;
  kind?: "primary" | "danger" | "ghost";
  hint?: string;
}

export interface MetricDef {
  id: string;
  label: string;
  value: string;
  tone?: "ok" | "warn" | "err" | "muted" | "accent";
}

export interface TabDef {
  id: string;
  label: string;
  sections: SectionDef[];
  actions: ActionDef[];
  metrics: MetricDef[];
  notes: string[];
  table?: TableDef;
}

export interface TableColumn {
  key: string;
  label: string;
  type?: "text" | "number" | "bool" | "badge" | "color";
  width?: string;
}

export type TableRow = Record<string, string | number | boolean>;

export interface TableDef {
  id: string;
  title: string;
  columns: TableColumn[];
  rows: TableRow[];
  emptyHint: string;
  addLabel: string;
  template: TableRow;
}

export interface ModuleDef {
  id: string;
  title: string;
  group: string;
  summary: string;
  api: string;
  slot: "left" | "right" | "center";
  order: number;
  icon: string;
  tabs: TabDef[];
}

const opt = (values: string[]): SelectOption[] => values.map((value) => ({ value, label: value }));

export const field = (
  key: string,
  label: string,
  type: FieldType,
  value: FieldDef["value"],
  extra: Partial<FieldDef> = {}
): FieldDef => ({ key, label, type, value, ...extra });

export const section = (id: string, title: string, fields: FieldDef[], hint?: string): SectionDef => ({
  id,
  title,
  fields,
  hint
});

export const action = (id: string, label: string, kind: ActionDef["kind"] = "ghost", hint?: string): ActionDef => ({
  id,
  label,
  kind,
  hint
});

export const metric = (id: string, label: string, value: string, tone: MetricDef["tone"] = "muted"): MetricDef => ({
  id,
  label,
  value,
  tone
});

export const tab = (
  id: string,
  label: string,
  sections: SectionDef[],
  actions: ActionDef[] = [],
  metrics: MetricDef[] = [],
  notes: string[] = [],
  table?: TableDef
): TabDef => ({ id, label, sections, actions, metrics, notes, table });

export { opt };
