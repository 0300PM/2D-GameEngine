# B2D Studio

Zintegrowane środowisko 2D Game Engine: edytor + narzędzia + runtime, zbudowane jako
aplikacja desktopowa **Tauri 2 + Vue 3**.

## Struktura

```
apps/studio                aplikacja (Tauri shell + Vue)
  src/main.ts              rejestracja pluginów
  src-tauri/               backend Rust: komendy studia, eksport, I/O projektu
packages/editor-core       @b2d/editor-core   stan, scena, rejestr pluginów, render
packages/editor-shell      @b2d/editor-shell  układ slotów, toolbar, paleta poleceń, motyw
packages/panel-hierarchy   @b2d/panel-hierarchy
packages/panel-inspector   @b2d/panel-inspector
packages/panel-viewport    @b2d/panel-viewport
packages/panel-console     @b2d/panel-console
packages/panel-files       @b2d/panel-files
packages/panel-graph       @b2d/panel-graph
packages/bridge-tauri      @b2d/bridge-tauri  mostek edytor ↔ Rust (fallback: WebBridge)
```

## Komendy

```sh
npm --prefix apps/studio install --install-links --no-workspaces --legacy-peer-deps
npm --prefix apps/studio run dev        # tylko UI (Vite, port 5178)
npm --prefix apps/studio run build      # vue-tsc + vite build
npm --prefix apps/studio run tauri dev  # okno desktopowe (dev)
npm --prefix apps/studio run tauri build# paczki msi/nsis/deb/appimage/dmg
```

## Architektura pluginów

Każdy panel to niezależny pakiet eksportujący obiekt `EditorPlugin`:

```ts
{
  id: "b2d.panel-example",
  name: "Przykład",
  version: "1.0.0",
  panels: [{ id: "example", title: "Przykład", slot: "right", component: ExamplePanel }],
  commands: [{ id: "example.run", title: "Uruchom", run: () => {} }],
  setup: (api) => api.log("gotowe")
}
```

Rejestracja odbywa się w `apps/studio/src/main.ts` — dodanie pakietu nie wymaga zmian w shellu.

## Mostek natywny

`@b2d/bridge-tauri` udostępnia `bridge.invoke(method, params)`. W oknie Tauri trafia do
komend Rust (`studio_info`, `runtime_status`, `report_frame`, `read_text_file`,
`write_text_file`, `list_project_files`, `export_project`, `path_exists`). W przeglądarce
automatycznie używa `WebBridge` opartego o `localStorage`, więc ten sam build działa w obu
środowiskach.

## Skróty

`Ctrl+N` nowy obiekt · `Ctrl+D` duplikuj · `Delete` usuń · `Ctrl+Z`/`Ctrl+Shift+Z` cofnij/ponów
`Ctrl+S` zapis sceny · `Ctrl+K` paleta poleceń · `Q`/`W` narzędzia · `G` siatka
